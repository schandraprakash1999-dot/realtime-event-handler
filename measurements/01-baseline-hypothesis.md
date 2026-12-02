# Measurement 1: FIFO baseline

## Hypothesis (commit this file before running the experiment)

H1: With the PREEMPT_RT kernel and the chosen fixed priorities, the FIFO
baseline will process the generated event stream with no queue overflow
under the nominal 1–10 ms event interval. Detection's high priority should
keep event-to-handler reaction latency relatively low, although host/VM
interference may produce outliers.

## Independent/dependent variables

- Independent condition: all application threads use SCHED_FIFO.
- Dependent variables: mean, median, p95, p99 and maximum reaction latency;
  handled events; generator queue drops; detection-to-handler queue drops.

## Procedure

- Run at least 60 seconds.
- Seed: 123456789 (unless changed and recorded).
- Verify PREEMPT_RT and all thread policies/priorities.
- Record VM and host configuration and host activity.
- Save raw `results.csv` and `snapshots.csv`.

## ## Results (SCHED_FIFO Baseline)

- **Hypothesis commit hash:** `c06dc63181cfe020d4bdc66223aba45625beaf6c`
- **Run date/time:** December 2, 2026 — exact experiment start time not recorded.
- **Kernel / PREEMPT_RT:** Ubuntu `#44.1-Ubuntu SMP PREEMPT_RT Fri Nov 13 16:34:50 UTC 2026`
- **VM vCPUs / RAM:** 2 vCPUs / 10 GiB RAM / 0 GiB swap.
- **Host CPU / host load:** Intel Core i5-1235U (CPU model reported by VM); host load during experiment not recorded.
- **Compiler version:** GCC 15.2.0 (Ubuntu 15.2.0-16ubuntu1).
- **Exact command:**
  ```bash
  sudo ./event_handler \
      --duration 60 \
      --seed 123456789 \
      --policy fifo \
      --cpu-generator 1 \
      --cpu-processing 0
  ```
- **Actual policies/priorities verified:**
  - Main: SCHED_FIFO, priority 1
  - Reporter: SCHED_FIFO, priority 10
  - Handler: SCHED_FIFO, priority 60
  - Detection: SCHED_FIFO, priority 80
  - Generator: SCHED_FIFO, priority 70
  - All five threads were independently verified using `chrt -p`.
- **Handled:** 9,545
- **Generator drops:** 0
- **Detection drops:** 0
- **Mean latency:** 266.226 µs
- **Median latency:** 248.850 µs
- **p95 latency:** 481.593 µs
- **p99 latency:** 658.307 µs
- **Maximum latency:** 1,539.184 µs
- **Difference from FIFO:** Not applicable — this is the SCHED_FIFO baseline. Compared with SCHED_OTHER, SCHED_FIFO had 46.578 µs lower mean latency (14.9%), 39.026 µs lower median latency (13.6%), 99.215 µs lower p95 latency (17.  1%), 269.588 µs lower p99 latency (29.1%), and 1,843.879 µs lower maximum latency (54.5%). It also handled 126 more events. Both runs recorded zero queue drops.
- **Interpretation:** The SCHED_FIFO baseline processed 9,545 events in approximately 60 seconds without generator or detection queue drops. Mean reaction latency was 266.226 µs, and 99% of measured reactions completed within appr  oximately 658.307 µs. All five threads were verified to use SCHED_FIFO with their intended fixed priorities. The results support the hypothesis that fixed-priority scheduling provides responsive event processing in this test env  ironment. This was one run in a virtualized environment and does not establish a guaranteed worst-case latency.
- **Deviations / anomalies:** The experiment ran for approximately 60 seconds using random seed 123456789, with the generator assigned to CPU 1 and processing threads assigned to CPU 0. No queue drops were observed. Exact experime  nt start time and host CPU load were not recorded. The experiment was conducted inside a virtualized environment, which may affect latency measurements.
