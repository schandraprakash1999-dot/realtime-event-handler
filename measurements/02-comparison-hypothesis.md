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

## Results (fill in only after the run)

- Hypothesis commit hash:
- Run date/time:
- Kernel / PREEMPT_RT:
- VM vCPUs / RAM:
- Host CPU / host load:
- Compiler version:
- Exact command:
- Actual policies verified:
- Handled:
- Generator drops:
- Detection drops:
- Mean latency:
- Median latency:
- p95 latency:
- p99 latency:
- Maximum latency:
- Difference from FIFO:
- Interpretation:
- Deviations / anomalies:
