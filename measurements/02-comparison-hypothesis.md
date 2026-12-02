# Measurement 2: SCHED_OTHER comparison

## Hypothesis (commit this file before running the experiment)

H2: Under the same event workload and CPU affinity, SCHED_OTHER will have
higher tail reaction latency (p99 and/or maximum) than the SCHED_FIFO
baseline because it does not provide the application's fixed-priority
preemption order. The size of the difference may be affected by VM host
scheduling and background load.

## Independent/dependent variables

- Independent condition: scheduling policy changes from SCHED_FIFO to
  SCHED_OTHER for all application threads.
- Dependent variables: mean, median, p95, p99 and maximum reaction latency;
  handled events; generator queue drops; detection-to-handler queue drops.

## Controlled variables

Keep duration, seed, CPU affinity, queue capacity, VM resources, kernel,
binary, host conditions and event-generation algorithm the same as the
baseline. Record any unavoidable differences.

## Procedure

- Run at least 60 seconds.
- Use the same seed as the baseline.
- Verify SCHED_OTHER with `chrt -p`; do not assume the requested policy worked.
- Save raw CSV files under comparison-specific names.

## ## Results (SCHED_OTHER Comparison)

- **Hypothesis commit hash:** `c06dc63181cfe020d4bdc66223aba45625beaf6c`
- **Run date/time:** December 2, 2026
- **Kernel / PREEMPT_RT:** Ubuntu `#44.1-Ubuntu SMP PREEMPT_RT Fri Nov 13 16:34:50 UTC 2026`
- **VM vCPUs / RAM:** 2 vCPUs / 10 GiB RAM / 0 GiB swap.
- **Host CPU / host load:** Intel Core i5-1235U (CPU model reported by VM);
- **Compiler version:** GCC 15.2.0 (Ubuntu 15.2.0-16ubuntu1).
- **Exact command:**
  ```bash
  sudo ./event_handler \
      --duration 60 \
      --seed 123456789 \
      --policy other \
      --cpu-generator 1 \
      --cpu-processing 0
  ```
- **Actual policies verified:** SCHED_OTHER was selected for the comparison run. Individual thread policies were not independently verified with `chrt -p` during this run.
- **Handled:** 9,419
- **Generator drops:** 0
- **Detection drops:** 0
- **Mean latency:** 312.804 µs
- **Median latency:** 287.876 µs
- **p95 latency:** 580.808 µs
- **p99 latency:** 927.895 µs
- **Maximum latency:** 3,383.063 µs
- **Difference from FIFO:**
  - Mean latency: 46.578 µs higher (+14.9%).
  - Median latency: 39.026 µs higher (+13.6%).
  - p95 latency: 99.215 µs higher (+17.1%).
  - p99 latency: 269.588 µs higher (+29.1%).
  - Maximum latency: 1,843.879 µs higher (+54.5%).
  - Handled 126 fewer events than SCHED_FIFO.
  - Both runs recorded zero queue drops.
- **Interpretation:** The SCHED_OTHER comparison run processed 9,419 events in approximately 60 seconds without generator or detection queue drops. Its mean reaction latency was 312.804 µs, and its 99th-percentile latency was 927.895 µs. Compared with SCHED_FIFO, SCHED_OTHER had approximately 14.9% higher mean latency and 29.1% higher 99th-percentile latency. These results support the hypothesis that fixed-priority SCHED_FIFO scheduling provides better event-processing responsiveness in this test environment. However, only one run per policy was performed, so repeated experiments would be needed to confirm the consistency of the difference. The measurements do not establish guaranteed worst-case latency.
- **Deviations / anomalies:** Both experiments ran for approximately 60 seconds using the same random seed and CPU assignments. No queue drops were observed. The SCHED_OTHER thread policies were not independently verified during the run. Exact experiment start time and host CPU load were not recorded. The experiments were conducted inside a virtualized environment, which may affect latency measurements.
