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

## Results (fill in only after the run)

- Hypothesis commit hash:
- Run date/time:
- Kernel / PREEMPT_RT:
- VM vCPUs / RAM:
- Host CPU / host load:
- Compiler version:
- Exact command:
- Actual policies/priorities verified:
- Handled:
- Generator drops:
- Detection drops:
- Mean latency:
- Median latency:
- p95 latency:
- p99 latency:
- Maximum latency:
- Interpretation:
- Deviations / anomalies:
