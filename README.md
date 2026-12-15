# Real-Time Event Handling with Deferred Processing

A C11/POSIX threads implementation of a real-time event-processing pipeline, evaluated on an Ubuntu virtual machine and a Raspberry Pi 5 running PREEMPT_RT Linux.

## 1. Objectives

- Detect events with minimal work and defer processing to a dedicated Handler.
- Evaluate reaction latency, queue losses and sustainable event rate.
- Compare SCHED_FIFO and SCHED_OTHER scheduling.
- Support simulated sensor events and physical GPIO events.
- Identify the system limit using progressive load tests and kernel traces.
- Evaluate trace-based CPU affinity improvements.

## 2. Architecture

```mermaid
flowchart TD
    A[Simulated sensor or GPIO input] --> G[Generator]
    G --> Q1[SPSC generator queue]
    Q1 --> D[Detection]
    D --> Q2[SPSC handler queue]
    Q2 --> H[Handler]
    H --> O[GPIO output in GPIO mode]
    H --> S[Shared statistics]
    S --> R[Reporter]
    H --> B[Preallocated results buffer]
    R --> C[Snapshot buffer]
    B --> F[CSV output after run]
    C --> F
```

| Thread | Responsibility | FIFO priority | Original CPU |
|---|---|---:|---:|
| Generator | Generate simulated events or receive GPIO edges | 70 | 1 |
| Detection | Forward events to Handler with minimal work | 80 | 0 |
| Handler | React, record latency and update statistics | 60 | 0 |
| Reporter | Copy statistics approximately once per second | 10 | 1 |
| Main | Initialize, coordinate shutdown and write results | 1 | Not fixed in this table |

Two fixed-capacity single-producer/single-consumer (SPSC) ring buffers carry event records. Counting semaphores notify consumers of pending work. A mutex configured to request `PTHREAD_PRIO_INHERIT` protects shared statistics. Detection does not acquire this mutex.

Normal simulated events arrive at random intervals of 1–10 ms. Sensor values use a sine wave plus deterministic pseudo-random noise, with a thread-local PRNG and logged seed. Fixed-interval load tests use absolute `CLOCK_MONOTONIC` sleeps. Results and snapshots are buffered in memory and written after the run. GPIO error paths may still perform diagnostic I/O; strict real-time error handling remains an improvement opportunity.

## 3. Platforms and dependencies

| Platform | Environment |
|---|---|
| VM | Ubuntu Linux, PREEMPT_RT, 2 virtual CPUs |
| Hardware | Raspberry Pi 5, 4 CPU cores, Debian 13 / Raspberry Pi OS |
| Pi kernel | `6.18.65+rpt-rpi-v8-rt` |
| Language | C11, POSIX threads |
| GPIO | libgpiod 2.2.1 (v2 API) |
| Analysis | Python 3, trace-cmd, KernelShark |

On the Raspberry Pi:

```bash
sudo apt update
sudo apt install build-essential git make pkg-config gpiod libgpiod-dev python3 trace-cmd
uname -a
nproc
pkg-config --modversion libgpiod
gpiodetect
```

KernelShark can be installed on a graphical Linux workstation with `sudo apt install kernelshark` where available.

## 4. Build and portability

```bash
make clean
make
```

**Current load-testing branch:** DR004 temporarily hardcodes Reporter affinity to CPU 3 in `src/main.c`. This requires CPU 3 to be available. For a two-core VM, restore the Reporter affinity argument to `config.cpu_generator` before building and pass `--cpu-handler 0`. A configurable Reporter affinity is recommended for future work.

`make clean` removes the current CSV outputs. Preserve measurement files before rebuilding. High-load tests use a result capacity of 25 million records and require substantial RAM and disk space.

## 5. Running the application

### Simulated FIFO baseline

```bash
sudo ./event_handler --mode simulated --duration 60 --seed 123456789 \
  --policy fifo --cpu-generator 1 --cpu-processing 0 --cpu-handler 0 \
  --interval-us 0
```

Use `--policy other` for the SCHED_OTHER comparison. These commands use the current load-testing interface; earlier VM revisions may not support all options.

### GPIO hardware mode

| Component | Connection |
|---|---|
| Push button | GPIO17 (physical pin 11) to GND; internal pull-up |
| LED | GPIO27 (physical pin 13) through a 220–330 ohm series resistor to GND |
| Ground | Common ground, e.g. physical pin 6 |

Use 3.3 V GPIO levels only. Power down before changing wiring. The input detects falling edges; the Handler toggles the output. The digital sensor value is represented by 1.0, not an analog reading.

```bash
sudo ./event_handler --mode gpio --duration 60 --seed 123456789 \
  --policy fifo --cpu-generator 1 --cpu-processing 0 --cpu-handler 0 \
  --gpio-chip /dev/gpiochip0 --gpio-input 17 --gpio-output 27
```

Check GPIO chip and line assignments with `gpiodetect` and `gpioinfo` before running.

### Fixed-rate load testing

```bash
sudo ./event_handler --mode simulated --duration 60 --seed 123456789 \
  --policy fifo --cpu-generator 1 --cpu-processing 0 --cpu-handler 0 \
  --interval-us 4
```

The target rate is 1,000,000 divided by interval in microseconds. An interval of zero selects the original random 1–10 ms mode. The 4 us interval requests 250,000 events/s. To reproduce the original load baseline, restore Reporter to CPU 1; to reproduce DR004, use Reporter CPU 3. Keep all other conditions unchanged.

## 6. Output and metrics

- `results.csv`: sequence, event timestamp, reaction latency in nanoseconds and sensor value.
- `snapshots.csv`: periodic elapsed time, handled count, queue drops and latency statistics.
- Final summary: generated/handled/recorded counts, losses, unrecorded results, actual rate and latency.

```bash
python3 calculate_latency.py results.csv
```

Simulated latency is measured from actual generation to the Handler reaction timestamp. GPIO latency is measured from the kernel edge-event timestamp to the timestamp after the GPIO output operation. It is not a direct electrical input-to-output measurement. An oscilloscope or logic analyzer is needed for that measurement.

Generation counts are inferred from handled events plus queue drops after draining. Rates use configured duration. Scheduled release lateness is not included in reaction latency. Result-buffer exhaustion is reported separately from event loss.

## 7. Baseline evaluation

All latency values below are in microseconds. These are historical measurements from their respective configurations, not results from one identical current binary.

| Experiment | Recorded/handled events | Mean | P95 | P99 | Max |
|---|---:|---:|---:|---:|---:|
| VM FIFO | 9545 | 266.226 | 481.593 | 658.307 | 1539.184 |
| VM OTHER | 9419 | 312.804 | 580.808 | 927.895 | 3383.063 |
| Pi simulated FIFO | 10859 | 6.846 | 7.370 | 11.315 | 34.075 |
| Pi GPIO FIFO | 126 | 22.570 | 31.537 | 47.769 | 64.444 |
| Pi GPIO OTHER | 74 | 27.952 | 35.619 | 60.722 | 61.574 |

These runs reported zero application queue drops. GPIO manual button counts differ, so they are not controlled throughput comparisons. VM and Pi results reflect different hardware and execution environments.

## 8. DR003 — Handler CPU affinity

An earlier GPIO experiment moved Handler from CPU 0 to CPU 2, separating it from higher-priority Detection. Reporter remained on CPU 1.

| Metric | Original GPIO FIFO | Handler CPU 2 |
|---|---:|---:|
| Recorded events | 126 | 432 |
| Mean reaction latency (us) | 22.570 | 19.757 |
| P99 (us) | 47.769 | 42.598 |
| Maximum (us) | 64.444 | 46.537 |
| Mean traced Handler wakeup-to-run delay (us) | 3.929 | 2.183 |
| Matched trace wakeups | 14 | 262 |

These preliminary results suggest a benefit, but unequal manual input counts and limited repetitions prevent strong causal conclusions. DR003 is separate from the DR004 experiment, which keeps Handler on CPU 0.

## 9. Part 3 — Progressive load testing

The proposed acceptance criterion is zero queue drops and at least 99% of the requested generation rate. This is an experimental criterion, not a verified assignment deadline. All runs lasted 60 seconds without tracing, using the original CPU allocation.

| Target events/s | Interval (us) | Recorded | Mean (us) | P99 (us) | Max (us) | Outcome |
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
| 250000 | 4 | 14485565 | 4.032 | 6.371 | 139.740 | FAIL |
| 250000 repeat | 4 | 14686582 | 3.981 | 4.296 | 254.555 | FAIL |

Highest tested passing rate: **200,000 events/s**. First tested failing rate: **250,000 events/s**. Both failing runs had zero queue drops and zero unrecorded results. Failure was a generation-rate shortfall, not queue overflow. The exact threshold and underlying throughput bottleneck remain unconfirmed.

## 10. Kernel tracing and worst-case analysis

```bash
mkdir -p measurements/traces/load-testing
sudo trace-cmd record \
  -o measurements/traces/load-testing/250000eps-sched.dat \
  -C mono -b 131072 \
  -e sched:sched_switch -e sched:sched_wakeup \
  -- ./event_handler --mode simulated --duration 2 --seed 123456789 \
  --policy fifo --cpu-generator 1 --cpu-processing 0 --cpu-handler 0 \
  --interval-us 4
```

The large trace buffer requires sufficient available RAM. Preserve CSV outputs immediately and use a distinct trace filename for each configuration.

```bash
sudo trace-cmd report -i measurements/traces/load-testing/250000eps-sched.dat \
  > measurements/traces/load-testing/250000eps-sched.txt

grep -iE 'lost|missed' measurements/traces/load-testing/250000eps-sched.txt | head
kernelshark measurements/traces/load-testing/250000eps-sched.dat
```

The first broad trace lost millions of trace records and was unsuitable for complete analysis. The shorter scheduler-only retry reported no losses in the text check. Tracing substantially changes performance and must be evaluated separately from untraced tests.

Worst traced event: sequence 169411, latency 521.556 us. Handler stopped running at 9774.696040, was awakened by Reporter at 9774.696516 and resumed at 9774.696517. The 477 us execution gap coincided with Reporter running at inherited priority and being repeatedly preempted by Generator. Together with the source code, this supports a shared-statistics mutex dependency. Since reaction is recorded before the mutex lock, blocking can delay subsequent queued events. The trace does not directly identify the mutex address or establish the untraced throughput bottleneck.

## 11. DR004 — Reporter CPU affinity optimization

Move Reporter from CPU 1 to CPU 3, retaining Generator on CPU 1 and Detection/Handler on CPU 0. Priorities and synchronization remain unchanged. CPU 2 has no assigned worker in this experiment; unassigned CPUs are not necessarily idle or isolated.

### Traced comparison (2 seconds)

| Metric | Baseline | Modified |
|---|---:|---:|
| Recorded events | 343841 | 384343 |
| Mean (us) | 5.509 | 5.347 |
| Median (us) | 5.352 | 5.222 |
| P95 (us) | 6.704 | 5.926 |
| P99 (us) | 9.889 | 8.889 |
| Maximum (us) | 521.556 | 57.740 |

Maximum observed latency decreased by **88.93%**. Reporter execution on CPU 3 was verified in the optimized trace; no Reporter priority-39 matches were found. This does not prove that mutex contention is eliminated.

### Untraced comparison (60 seconds)

| Metric | Baseline 1 | Baseline 2 | Modified |
|---|---:|---:|---:|
| Recorded events | 14485565 | 14686582 | 14586225 |
| Actual events/s | 241426.083 | 244776.367 | 243103.750 |
| Target achieved | 96.570% | 97.911% | 97.242% |
| Mean (us) | 4.032 | 3.981 | 4.024 |
| Median (us) | 3.888 | 3.945 | 3.981 |
| P95 (us) | 4.760 | 4.166 | 4.204 |
| P99 (us) | 6.371 | 4.296 | 4.352 |
| Maximum (us) | 139.740 | 254.555 | 221.741 |
| Queue drops | 0 | 0 | 0 |
| Unrecorded results | 0 | 0 | 0 |

The modification reduced the observed traced spike but did not consistently improve untraced latency or satisfy the 99% throughput criterion. It is conditionally adopted as a Pi-specific candidate, not a proven general improvement.

## 12. Repository organization

```text
realtime-event-handler/
├── README.md
├── Makefile
├── include/
│   ├── common.h
│   └── gpio.h
├── src/
│   ├── main.c
│   ├── threads.c
│   ├── queues.c
│   ├── gpio.c
│   └── output.c
├── calculate_latency.py
├── analyze_trace.py
├── decisions/
│   ├── DR001-synchronization.md
│   ├── DR002-scheduling.md
│   ├── DR003-cpu-affinity-optimization.md
│   └── DR004-reporter-affinity-optimization.md
└── measurements/
    ├── 04-pi5-load-testing.md
    ├── 05-pi5-trace-analysis.md
    ├── 06-pi5-optimization-evaluation.md
    ├── data/
    └── traces/
```

Selected documentation and analysis paths are shown; earlier measurement sheets and raw data may also be present. Large CSV and trace files should be preserved separately or managed with appropriate large-file storage rather than committed blindly to GitHub.

## 13. Design records and measurement documentation

- [DR001: Synchronization](decisions/DR001-synchronization.md)
- [DR002: Scheduling](decisions/DR002-scheduling.md)
- [DR003: Handler CPU affinity](decisions/DR003-cpu-affinity-optimization.md)
- [DR004: Reporter CPU affinity](decisions/DR004-reporter-affinity-optimization.md)
- [Measurement 04: Progressive load testing](measurements/04-pi5-load-testing.md)
- [Measurement 05: Kernel trace analysis](measurements/05-pi5-trace-analysis.md)
- [Measurement 06: Optimization evaluation](measurements/06-pi5-optimization-evaluation.md)

## 14. Limitations and future work

- Observed maximum latency is not a guaranteed worst-case bound.
- VM host scheduling and hardware/OS interference remain uncontrolled.
- Manual GPIO inputs are not a reproducible high-rate physical stimulus; electrical latency remains unmeasured.
- Kernel GPIO event losses are not independently quantified by application queue-drop counters.
- Tracing introduces overhead; short traced runs and longer untraced runs must not be directly equated.
- Fixed-interval absolute sleeps may cause catch-up bursts. Investigate release lateness and Generator overhead independently.
- Make Reporter CPU configurable and log it in the run configuration.
- Repeat matched experiments, investigate mutex contention and validate the throughput limit.
- Verify hypothesis commit history and add KernelShark screenshots to the final report.

## 15. Technical references

- [Linux scheduling policies — sched(7)](https://man7.org/linux/man-pages/man7/sched.7.html)
- [POSIX mutex priority protocols](https://pubs.opengroup.org/onlinepubs/9799919799/functions/pthread_mutexattr_setprotocol.html)
- [Linux real-time documentation](https://docs.kernel.org/core-api/real-time/index.html)
- [libgpiod documentation](https://libgpiod.readthedocs.io/)
- [KernelShark](https://kernelshark.org/)

These are suggested technical reference entry points; source passages and versions should be checked when preparing the final report.

## 16. Conclusion

The project demonstrates deferred event processing using POSIX threads, bounded queues, counting semaphores and priority-inheritance synchronization on PREEMPT_RT Linux. The Raspberry Pi supports physical GPIO events and high-rate simulated experiments. Progressive load testing identified a generation-rate limitation between the tested 200,000 and 250,000 events/s configurations. Kernel tracing exposed a mutex-related latency mechanism, and Reporter affinity modification reduced a traced latency spike without resolving the original throughput failure. Further controlled measurements are required to establish robust performance improvements.
