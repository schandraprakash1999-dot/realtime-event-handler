
import sys
import re
import subprocess
import statistics
from decimal import Decimal
from collections import Counter

def percentile(values, p):
    values = sorted(values)
    index = (len(values) - 1) * p / 100
    lower = int(index)
    upper = min(lower + 1, len(values) - 1)
    return values[lower] + (
        values[upper] - values[lower]
    ) * (index - lower)


def analyze_trace(filename):
    pending = {}
    delays = []
    cpus = Counter()
    unmatched = 0

    process = subprocess.Popen(
        ["trace-cmd", "report", "-i", filename],
        stdout=subprocess.PIPE,
        text=True
    )

    for line in process.stdout:
        timestamp = re.search(
            r"(\d+\.\d+):\s+sched_", line
        )

        if not timestamp:
            continue

        ts = Decimal(timestamp.group(1))

        # Detection wakes Handler
        if "sched_wakeup:" in line:
            match = re.search(
                r"Detection-\d+.*sched_wakeup:\s+"
                r"Handler:(\d+)\s+\[39\]",
                line
            )

            if match:
                tid = int(match.group(1))
                if tid not in pending:
                    pending[tid] = ts

        # Handler starts executing
        elif "sched_switch:" in line:
            match = re.search(
                r"==>\s+Handler:(\d+)\s+\[39\]",
                line
            )

            if match:
                tid = int(match.group(1))

                if tid in pending:
                    delay = float(
                        (ts - pending.pop(tid)) * 1000000
                    )

                    if delay >= 0:
                        delays.append(delay)

                        cpu = re.search(
                            r"\[(\d{3})\]", line
                        )

                        if cpu:
                            cpus[int(cpu.group(1))] += 1
                    else:
                        unmatched += 1

    if process.wait() != 0:
        print("Failed to read:", filename)
        return

    if not delays:
        print("No matching events:", filename)
        return

    print("\nFile:", filename)
    print("-" * 60)
    print(f"Matched events : {len(delays)}")
    print(f"Mean           : {statistics.mean(delays):.3f} us")
    print(f"Median         : {statistics.median(delays):.3f} us")
    print(f"P95            : {percentile(delays, 95):.3f} us")
    print(f"P99            : {percentile(delays, 99):.3f} us")
    print(f"Minimum        : {min(delays):.3f} us")
    print(f"Maximum        : {max(delays):.3f} us")
    print(f"Std deviation  : {statistics.pstdev(delays):.3f} us")
    print(f"Unmatched wakes: {len(pending) + unmatched}")
    print(f"CPU distribution: {dict(cpus)}")


if len(sys.argv) < 2:
    print("Usage: python3 analyze_trace.py trace1.dat trace2.dat")
    sys.exit(1)

for filename in sys.argv[1:]:
    analyze_trace(filename)
