# Real-Time Event Handler

Deferred event processing in C11 using POSIX threads, bounded queues and Linux real-time scheduling.

The project was developed on an Ubuntu virtual machine and extended to a Raspberry Pi 5 running PREEMPT_RT. It supports simulated sensor events and physical GPIO button-to-LED reactions. The evaluation compares scheduling policies, identifies the system's load limit and investigates latency using kernel traces.

## 1. Architecture

```mermaid
flowchart TD
    A[Simulated sensor or GPIO17 button] --> G[Generator]
    G -->|Counting semaphore| Q1[SPSC generator queue]
    Q1 --> D[Detection]
    D -->|Counting semaphore| Q2[SPSC handler queue]
    Q2 --> H[Handler]
    H --> O[GPIO27 LED in GPIO mode]
    H --> S[Shared statistics mutex]
    S --> R[Reporter]
    H --> B[Results buffer]
    R --> P[Snapshot buffer]
    B --> F[CSV output after run]
    P --> F
```

| Thread | Responsibility | SCHED_FIFO priority | Original CPU |
|---|---|---:|---:|
| Generator | Generate simulated events or receive GPIO falling edges | 70 | 1 |
| Detection | Forward events from the generator queue to the handler queue | 80 | 0 |
| Handler | Process events, react, record latency and update statistics | 60 | 0 |
| Reporter | Copy statistics into a snapshot approximately once per second | 10 | 1 |
| Main | Initialize threads, coordinate shutdown and write CSV files | 1 | Not explicitly pinned |

- **DR001:** Fixed-capacity SPSC ring buffers and counting semaphores preserve pending event notifications; a mutex requesting priority inheritance protects shared statistics.
- **DR002:** Fixed real-time priorities and CPU affinity separate event production from processing.
- Detection avoids the statistics mutex. Normal event processing uses preallocated buffers rather than dynamic allocation or console output.
- Queue overflow is counted explicitly. Priority inheritance mitigates priority inversion but cannot eliminate all blocking.
- Simulated sensor values use a 0.5 Hz sine wave with pseudo-random noise. The original random delay is 1–10 ms; fixed-interval load generation uses absolute monotonic-clock sleeps.
- GPIO mode uses libgpiod blocking edge waits with a 100 ms timeout for shutdown checks. Periodic Generator wakeups do not necessarily represent button presses.

## 2. Test environments

| Property | Ubuntu VM | Raspberry Pi 5 |
|---|---|---|
| CPU cores | 2 virtual CPUs | 4 |
| OS | Ubuntu Linux | Debian 13 / Raspberry Pi OS |
| Kernel | PREEMPT_RT | 6.18.65+rpt-rpi-v8-rt |
| Compiler | GCC 15.2.0 | GCC 14.2.0 |
| Event source | Simulated | Simulated or GPIO |
| GPIO library | Not needed for original simulated revision | libgpiod 2.2.1 |

The current Pi load-testing branch uses the libgpiod v2 API. Its latest experimental configuration hardcodes Reporter to CPU 3 in `src/main.c`; use a four-core system or restore Reporter to `config.cpu_generator` for the two-core VM. The older VM revision does not necessarily support newer command-line options.

## 3. Build and setup

On Raspberry Pi OS:

```bash
sudo apt update
sudo apt install build-essential git make pkg-config gpiod libgpiod-dev python3 trace-cmd
uname -r
nproc
pkg-config --modversion libgpiod
gpiodetect
```

From the project directory:

```bash
make clean
make
./event_handler --help
```

Save any existing `results.csv` and `snapshots.csv` before rebuilding or starting another experiment, because these files can be overwritten or removed by the build.

## 4. Physical GPIO experiment

| Connection | Configuration |
|---|---|
| GPIO chip | /dev/gpiochip0 (verify on your system) |
| Input | GPIO17 (physical pin 11), push button to GND |
| Input bias | Internal pull-up |
| Edge | Falling |
| Output | GPIO27 (physical pin 13), LED through a suitable series resistor |
| Clock | CLOCK_MONOTONIC |

Use the board's 3.3 V GPIO levels and disconnect power before wiring. Check the GPIO line assignments with `gpioinfo`.

### GPIO SCHED_FIFO

```bash
sudo ./event_handler --mode gpio --duration 60 --seed 123456789 \
  --policy fifo --cpu-generator 1 --cpu-processing 0 --cpu-handler 0 \
  --gpio-chip /dev/gpiochip0 --gpio-input 17 --gpio-output 27
```

### GPIO SCHED_OTHER

```bash
sudo ./event_handler --mode gpio --duration 60 --seed 123456789 \
  --policy other --cpu-generator 1 --cpu-processing 0 --cpu-handler 0 \
  --gpio-chip /dev/gpiochip0 --gpio-input 17 --gpio-output 27
```

Press the button during the run. The Handler toggles the LED in response to received edges. The recorded GPIO sensor value of 1.0 is a digital event marker, not an analog measurement.

These commands use the current load-testing interface. To reproduce the historical GPIO baselines, restore Reporter affinity to CPU 1 as described in Section 6. To reproduce DR003, use `--cpu-handler 2` with Reporter still on CPU 1.

## 5. Simulated mode and controlled load

### Original random intervals

```bash
sudo ./event_handler --mode simulated --duration 60 --seed 123456789 \
  --policy fifo --cpu-generator 1 --cpu-processing 0 --cpu-handler 0 \
  --interval-us 0
```

Use `--policy other` for the normal scheduling comparison.

### Fixed interval (200,000 events/s)

```bash
sudo ./event_handler --mode simulated --duration 60 --seed 123456789 \
  --policy fifo --cpu-generator 1 --cpu-processing 0 --cpu-handler 0 \
  --interval-us 5
```

The nominal rate is 1,000,000 divided by the interval in microseconds. An interval of 4 µs requests 250,000 events/s.

## 6. CPU configurations and reproducibility

| Configuration | Generator | Detection | Handler | Reporter |
|---|---:|---:|---:|---:|
| Original baseline / VM | 1 | 0 | 0 | 1 |
| DR003 — GPIO Handler optimization | 1 | 0 | 2 | 1 |
| DR004 — simulated load optimization | 1 | 0 | 0 | 3 |

DR003 and DR004 were evaluated separately. DR004 does not combine the two optimizations.

The Handler affinity is configurable through `--cpu-handler`. The Reporter affinity is currently selected in `src/main.c`:

```c
/* Original baseline */
thread_start(reporter_thread, 10, config.cpu_generator, ...);

/* DR004 experimental change */
thread_start(reporter_thread, 10, 3, ...);
```

The snippets show the relevant argument only; retain the remaining parameters in the real source. Restore the original Reporter argument and rebuild for baseline measurements, then change only that argument for the DR004 comparison. There is no implemented `--cpu-reporter` option in the supplied code. CPU 3 is not isolated from system tasks.

While the application is running, verify the task model in another terminal:

```bash
ps -T -p "$(pgrep -n -x event_handler)" -o pid,tid,cls,rtprio,psr,comm
```

## 7. Measurement methodology

- `results.csv`: event sequence, monotonic timestamp, reaction latency in nanoseconds and sensor value.
- `snapshots.csv`: elapsed time, handled count, queue drops and periodic latency statistics.
- Final summary: generated/handled/recorded events, losses, target-rate achievement and unrecorded results.

```bash
python3 calculate_latency.py results.csv
```

Simulated latency starts when the Generator actually creates an event. GPIO latency starts at the kernel GPIO edge timestamp and ends at the software timestamp after the output operation. Electrical input-to-output delay is a separate measurement using external instrumentation.

Generation counts are inferred from handled events plus both queue drop counts after draining. Event rate uses configured duration. The result buffer was increased from 7 million to 25 million records during extended load testing; the queue capacity remained 65,536 array entries. The ring-buffer implementation reserves one empty slot. Large CSVs require substantial storage and RAM for analysis.

## 8. Baseline performance

Historical recorded runs, with latency in microseconds.

| Experiment | Events | Mean | Median | P95 | P99 | Min | Max |
|---|---:|---:|---:|---:|---:|---:|---:|
| VM FIFO simulated | 9,545 | 266.226 | 248.850 | 481.593 | 658.307* | 10.841 | 1539.184 |
| VM OTHER simulated | 9,419 | 312.804 | 287.876 | 580.808 | 927.895 | 8.293 | 3383.063 |
| Pi FIFO simulated | 10,859 | 6.846 | 6.889 | 7.370 | 11.315 | 5.648 | 34.075 |
| Pi OTHER simulated | 10,754 | 8.788 | 8.778 | 9.593 | 13.889 | 6.796 | 78.130 |
| Pi GPIO FIFO | 126 | 22.570 | 23.064 | 31.537 | 47.769 | 9.130 | 64.444 |
| Pi GPIO OTHER | 74 | 27.952 | 27.000 | 35.619 | 60.722 | 15.685 | 61.574 |

*VM FIFO P99 is approximate. All listed baseline runs reported zero application queue drops. The GPIO event counts differ because button presses were manual. The VM, simulated Pi and physical GPIO experiments use different event paths and must not be interpreted as identical workloads.

## 9. DR003 — Handler CPU affinity

Moving Handler from CPU 0 to CPU 2 removes direct scheduling competition with Detection on CPU 0.

| Metric | Baseline | Handler CPU 2 |
|---|---:|---:|
| GPIO recorded events | 126 | 432 |
| Mean reaction latency (µs) | 22.570 | 19.757 |
| P99 reaction latency (µs) | 47.769 | 42.598 |
| Max reaction latency (µs) | 64.444 | 46.537 |
| Mean traced scheduling delay (µs) | 3.929 | 2.183 |
| Max traced scheduling delay (µs) | 6 | 4 |
| Matched trace samples | 14 | 262 |

Observed mean scheduling delay decreased by approximately 44.44%. Mean GPIO reaction latency decreased by 12.46%. These are preliminary comparisons with unequal manual input counts; optimized queue-loss data was not independently supplied for this experiment.

## 10. Progressive load testing — Part 3

All measurements below used simulated mode, SCHED_FIFO, baseline CPU affinity and 60-second untraced runs.

Experimental acceptance criteria: zero queue overflow and at least 99% target-rate achievement. The 99% criterion was chosen for this study and is not an independently verified assignment deadline.

| Target events/s | Interval (µs) | Recorded | Mean (µs) | P99 (µs) | Max (µs) | Result |
|---:|---:|---:|---:|---:|---:|---|
| 100 | 10000 | 6001 | 7.261 | 13.408 | 35.982 | PASS |
| 200 | 5000 | 12001 | 6.832 | 12.148 | 35.426 | PASS |
| 500 | 2000 | 30001 | 6.283 | 10.778 | 36.038 | PASS |
| 1000 | 1000 | 60001 | 6.121 | 8.555 | 32.926 | PASS |
| 2000 | 500 | 120001 | 5.942 | 7.149 | 30.889 | PASS |
| 5000 | 200 | 300001 | 5.824 | 6.704 | 26.426 | PASS |
| 10000 | 100 | 600001 | 5.791 | 6.592 | 31.445 | PASS |
| 20000 | 50 | 1200001 | 5.473 | 6.037 | 27.871 | PASS |
| 50000 | 20 | 3000001 | 5.204 | 5.518 | 66.166 | PASS |
| 100000 | 10 | 6000001 | 4.583 | 5.000 | 57.000 | PASS |
| 125000 | 8 | 7500001 | 3.787 | 4.648 | 64.351 | PASS |
| 166667 | 6 | 10000002 | 3.875 | 4.019 | 63.389 | PASS |
| 200000 | 5 | 12000001 | 3.756 | 4.130 | 64.926 | PASS |
| 250000 | 4 | 14485565 | 4.032 | 6.371 | 139.740 | **FAIL** |
| 250000 repeat | 4 | 14686582 | 3.981 | 4.296 | 254.555 | **FAIL** |

All runs had zero reported queue drops and zero unrecorded results.

**Highest passing tested rate:** 200,000 events/s.  
**First reproducible failing tested rate:** 250,000 events/s (96.570% and 97.911% achieved).

The failure was a generation-rate shortfall, not a queue overflow. The exact boundary and the underlying throughput bottleneck are not established.

## 11. Kernel tracing and worst-case analysis

Record on the Pi and open in KernelShark on a graphical Linux desktop. Use the original Reporter affinity for the baseline trace.

```bash
mkdir -p measurements/traces/load-testing
sudo trace-cmd record \
  -o measurements/traces/load-testing/reproduction-baseline.dat \
  -C mono -b 131072 \
  -e sched:sched_switch -e sched:sched_wakeup \
  -- ./event_handler --mode simulated --duration 2 --seed 123456789 \
  --policy fifo --cpu-generator 1 --cpu-processing 0 --cpu-handler 0 \
  --interval-us 4
```

Use a new trace filename for each experiment to preserve the original evidence. The 128 MiB per-CPU buffer requires sufficient available RAM. Save the paired CSVs immediately after recording.

```bash
sudo trace-cmd report -i measurements/traces/load-testing/reproduction-baseline.dat \
  > measurements/traces/load-testing/reproduction-baseline.txt

grep -iE 'lost|missed' measurements/traces/load-testing/reproduction-baseline.txt | head
```

Copy the DAT file to the VM over SSH, replacing PI_IP with the actual address:

```bash
scp rasp@PI_IP:~/realtime-event-handler/measurements/traces/load-testing/reproduction-baseline.dat .
kernelshark reproduction-baseline.dat
```

For the earlier GPIO trace comparison (if raw traces are locally available):

```bash
sudo python3 analyze_trace.py \
  measurements/traces/pi5-gpio-fifo-trace.dat \
  measurements/traces/pi5-gpio-optimized-trace.dat
```

### Observed worst case at 250,000 events/s

The initial broad trace lost 4,852,074 kernel trace records on CPU 1. The scheduler-only retry had no lost/missed matches in the report check, but still affected timing.

Event 169411 in the two-second baseline trace recorded 521.556 µs reaction latency.

| Timestamp (s) | Observation |
|---|---|
| 9774.696034 | Reporter observed with inherited internal priority 39; Generator scheduled |
| 9774.696040 | Handler enters sleeping state on CPU 0 |
| 9774.696042–9774.696508 | Detection and idle repeatedly alternate |
| 9774.696516 | Reporter wakes Handler |
| 9774.696517 | Handler resumes; Reporter observed back at normal priority 89 |

The Handler execution gap was approximately 477 µs. Reporter shares the statistics mutex with Handler and can be preempted by the higher-priority Generator despite priority inheritance. The priority boost and wakeup pattern strongly support this mutex-related blocking explanation. The Handler records its reaction timestamp before locking the statistics mutex, so such blocking can delay subsequent queued events. The trace does not identify the exact lock address or prove the cause of the original untraced throughput failure. IRQ and timer details were not captured in the scheduler-only retry.

## 12. DR004 — Reporter CPU affinity optimization

The Reporter was moved from CPU 1 to CPU 3 without changing other worker affinities, priorities or synchronization.

### Traced comparison (2 seconds)

| Metric | Baseline | Reporter CPU 3 |
|---|---:|---:|
| Recorded events | 343841 | 384343 |
| Mean (µs) | 5.509 | 5.347 |
| Median (µs) | 5.352 | 5.222 |
| P95 (µs) | 6.704 | 5.926 |
| P99 (µs) | 9.889 | 8.889 |
| Min (µs) | 2.018 | 2.019 |
| Max (µs) | 521.556 | 57.740 |

Maximum observed traced latency decreased by **88.93%**. The optimized trace verified Reporter execution on CPU 3. No Reporter priority-39 records were found in the selected search; this does not prove that all mutex contention was removed.

### Untraced comparison (60 seconds)

| Metric | Baseline 1 | Baseline 2 | Reporter CPU 3 |
|---|---:|---:|---:|
| Generated and handled | 14485565 | 14686582 | 14586225 |
| Actual events/s | 241426.083 | 244776.367 | 243103.750 |
| Target achieved | 96.570% | 97.911% | 97.242% |
| Mean (µs) | 4.032 | 3.981 | 4.024 |
| Median (µs) | 3.888 | 3.945 | 3.981 |
| P95 (µs) | 4.760 | 4.166 | 4.204 |
| P99 (µs) | 6.371 | 4.296 | 4.352 |
| Min (µs) | 1.537 | 1.612 | 1.666 |
| Max (µs) | 139.740 | 254.555 | 221.741 |
| Queue drops | 0 | 0 | 0 |
| Unrecorded results | 0 | 0 | 0 |
| Meets throughput criterion | No | No | No |

The optimization addresses a trace-supported latency mechanism but did not solve the original throughput failure. Untraced latency improvement was inconclusive. DR004 remains a conditional experimental design change rather than a proven general improvement.

## 13. Repository structure and documentation

```text
realtime-event-handler/
├── README.md
├── Makefile
├── analyze_trace.py
├── calculate_latency.py
├── include/
│   ├── common.h
│   └── gpio.h
├── src/
│   ├── main.c
│   ├── threads.c
│   ├── queues.c
│   ├── gpio.c
│   └── output.c
├── tools/
│   └── analyze.py
├── decisions/
│   ├── DR001-synchronization.md
│   ├── DR002-scheduling.md
│   ├── DR003-cpu-affinity-optimization.md
│   └── DR004-reporter-affinity-optimization.md
└── measurements/
    ├── 01-pi5-fifo-baseline.md
    ├── 02-pi5-other-comparison.md
    ├── 03-pi5-gpio-fifo-baseline.md
    ├── 04-pi5-gpio-other-comparison.md
    ├── 05-pi5-load-testing.md
    ├── 06-pi5-trace-analysis.md
    ├── 07-pi5-optimization-evaluation.md
    ├── data/
    │   └── load-testing/
    │       ├── baseline/
    │       └── optimized/
    └── traces/
        └── load-testing/
```

### Decision records

- [DR001 — Synchronization](decisions/DR001-synchronization.md)
- [DR002 — Scheduling](decisions/DR002-scheduling.md)
- [DR003 — Handler CPU affinity](decisions/DR003-cpu-affinity-optimization.md)
- [DR004 — Reporter CPU affinity](decisions/DR004-reporter-affinity-optimization.md)

If DR004 still lacks its Markdown extension, rename it with `git mv decisions/DR004-reporter-affinity-optimization decisions/DR004-reporter-affinity-optimization.md` before publishing.

### Measurement sheets

- [01 — Pi simulated FIFO baseline](measurements/01-pi5-fifo-baseline.md)
- [02 — Pi simulated OTHER comparison](measurements/02-pi5-other-comparison.md)
- [03 — Pi GPIO FIFO baseline](measurements/03-pi5-gpio-fifo-baseline.md)
- [04 — Pi GPIO OTHER comparison](measurements/04-pi5-gpio-other-comparison.md)
- [05 — Load testing](measurements/05-pi5-load-testing.md)
- [06 — Trace analysis](measurements/06-pi5-trace-analysis.md)
- [07 — Optimization evaluation](measurements/07-pi5-optimization-evaluation.md)

## 14. Large experimental datasets

For a compact repository, retain source code, decisions, measurement sheets, original small Pi CSVs, load-test summaries, snapshots and the worst-case trace excerpt. Large raw CSVs and DAT traces can be supplied separately; their availability on GitHub depends on which files were successfully uploaded.

Preserve all original data locally. To create a separate archive from the project directory:

```bash
zip -r -9 ../measurements.zip measurements/
```

Check the archive with `unzip -t ../measurements.zip`. Do not delete the original raw data. Compiled objects, executable and root-level temporary CSV outputs need not be versioned. Avoid staging the complete directory blindly.

## 15. Limitations and future work

- The measured maximum is not a guaranteed worst-case latency bound.
- Manual GPIO stimuli are not comparable to controlled high-rate simulated events; button bounce and kernel GPIO losses are not independently quantified.
- Reaction latency excludes scheduled-release lateness; absolute sleeps may cause catch-up bursts.
- Trace overhead significantly changes system behavior.
- Historical tests use different sample sizes and only limited repetitions.
- Investigate Generator execution and release lateness to explain the remaining generation-rate bottleneck.
- Make Reporter CPU configurable and log the selected affinity.
- Repeat comparable tests and check the coursework's original load scenario and deadline.
- Include the peer review, KernelShark screenshots and source verification in the final report.

## 16. Technical reference entry points

- [Linux scheduling policies](https://man7.org/linux/man-pages/man7/sched.7.html)
- [POSIX mutex priority protocols](https://pubs.opengroup.org/onlinepubs/9799919799/functions/pthread_mutexattr_setprotocol.html)
- [Linux real-time documentation](https://docs.kernel.org/core-api/real-time/index.html)
- [libgpiod documentation](https://libgpiod.readthedocs.io/)
- [KernelShark](https://kernelshark.org/)

These links are reference starting points, not a record of source passages verified for the final report.

## Conclusion

The project demonstrates deferred event processing on PREEMPT_RT Linux using POSIX threads, bounded queues and counting semaphores. The Raspberry Pi sustained a tested 200,000 simulated events/s, while the 250,000 events/s configuration repeatedly failed the chosen 99% throughput criterion without queue losses. Kernel trace analysis motivated separating Reporter from Generator, reducing a traced latency spike substantially. The untraced throughput limitation remains unresolved and requires further investigation.
