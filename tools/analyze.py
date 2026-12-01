#!/usr/bin/env python3
"""Summarize event reaction latency from results.csv using only Python's stdlib."""
import csv
import statistics
import sys

def percentile(values, p):
    """Nearest-rank percentile (p in [0, 100])."""
    ordered = sorted(values)
    if not ordered:
        return 0
    rank = max(1, int((p / 100.0) * len(ordered) + 0.999999))
    return ordered[min(rank - 1, len(ordered) - 1)]

path = sys.argv[1] if len(sys.argv) > 1 else "results.csv"
with open(path, newline="", encoding="utf-8") as handle:
    rows = list(csv.DictReader(handle))

latencies_us = [int(row["reaction_latency_ns"]) / 1000.0 for row in rows]
if not latencies_us:
    raise SystemExit("No handled events found in " + path)

print("File:", path)
print("Handled events:", len(latencies_us))
print("Mean latency (us):", round(statistics.fmean(latencies_us), 3))
print("Median latency (us):", round(statistics.median(latencies_us), 3))
for p in (95, 99):
    print(f"p{p} latency (us):", round(percentile(latencies_us, p), 3))
print("Minimum latency (us):", round(min(latencies_us), 3))
print("Maximum latency (us):", round(max(latencies_us), 3))
