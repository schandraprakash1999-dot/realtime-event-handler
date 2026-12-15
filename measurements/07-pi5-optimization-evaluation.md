# Measurement 06 — Reporter affinity optimization evaluation

## Objective and hypothesis

Evaluate whether moving Reporter from CPU 1 to CPU 3 reduces the mutex-related interference identified in Measurement 05. Expected outcome: lower latency spikes; throughput improvement is uncertain. This is a consolidated evaluation of completed measurements, not evidence of a pre-run hypothesis commit.

## Controlled configuration

Raspberry Pi 5 PREEMPT_RT, simulated mode, FIFO, seed 123456789, interval 4 µs, target 250000 events/s. Detection CPU 0 priority 80, Handler CPU 0 priority 60, Generator CPU 1 priority 70, Reporter priority 10. Only Reporter affinity changes from CPU 1 to CPU 3. Compare 60-second untraced runs separately from two-second scheduler-traced runs. Use the same trace clock, buffer and scheduler events as Measurement 05.

## Untraced results (60 seconds)

| Metric | Baseline 1 | Baseline 2 | Modified |
|---|---:|---:|---:|
| Generated / handled / recorded | 14485565 | 14686582 | 14586225 |
| Actual events/s | 241426.083 | 244776.367 | 243103.750 |
| Target achieved | 96.570% | 97.911% | 97.242% |
| Queue drops | 0 | 0 | 0 |
| Unrecorded results | 0 | 0 | 0 |
| Mean µs | 4.032 | 3.981 | 4.024 |
| Median µs | 3.888 | 3.945 | 3.981 |
| P95 µs | 4.760 | 4.166 | 4.204 |
| P99 µs | 6.371 | 4.296 | 4.352 |
| Minimum µs | 1.537 | 1.612 | 1.666 |
| Maximum µs | 139.740 | 254.555 | 221.741 |
| Meets proposed 99% criterion | No | No | No |

The modified run falls 413775 events short of the nominal 15 million. These are not queue drops. The generated count is inferred from handled events plus queue drops. Modified throughput and maximum latency lie between the two baseline observations. A consistent improvement is not demonstrated.

## Traced results (2 seconds)

| Metric | Baseline | Modified | Change |
|---|---:|---:|---:|
| Recorded events | 343841 | 384343 | +11.78% |
| Mean µs | 5.509 | 5.347 | −2.94% |
| Median µs | 5.352 | 5.222 | −2.43% |
| P95 µs | 6.704 | 5.926 | −11.60% |
| P99 µs | 9.889 | 8.889 | −10.11% |
| Minimum µs | 2.018 | 2.019 | +0.05% |
| Maximum µs | 521.556 | 57.740 | −88.93% |

Maximum observed latency decreased by 463.816 µs. Recorded rates were 171920.5 and 192171.5 events/s respectively; full traced run summaries were not supplied, so these are recorded rates, not independently verified generation rates. Both traces returned no matches in the lost/missed-record search.

## Scheduling verification

Modified trace excerpts:

```text
<idle>-0 [003] d..2. 10440.490446: sched_switch: swapper/3:0 [120] R ==> Reporter:4261 [89]
<idle>-0 [003] d..2. 10441.490445: sched_switch: swapper/3:0 [120] R ==> Reporter:4261 [89]
<idle>-0 [003] d..2. 10442.490439: sched_switch: swapper/3:0 [120] R ==> Reporter:4261 [89]
```

These observations confirm Reporter execution on CPU 3 at its normal priority. Searching the modified trace for `Reporter:` and `[39]` returned no matches. This does not prove that mutex contention is eliminated.

## Evaluation and conclusion

The traced experiment supports the hypothesis that Reporter separation can reduce latency spikes. The untraced comparison does not establish a repeatable benefit, and the original throughput failure remains unresolved. The improvement addresses an observed blocking mechanism rather than a proven root cause of generation-rate shortfall. No deadline guarantee can be inferred from these measurements.

Limitations include one modified run per condition, different recorded event counts, trace overhead, inferred generation counts, configured rather than measured generation duration, and the hardcoded CPU 3 affinity. CPU 3 is not isolated from OS tasks. Repeat runs with configurable Reporter affinity and investigate Generator release lateness and scheduling overhead separately.

## Evidence files

- `measurements/data/load-testing/baseline/250000eps-{summary.txt,results.csv,snapshots.csv}`
- `measurements/data/load-testing/baseline/250000eps-repeat-{summary.txt,results.csv,snapshots.csv}`
- `measurements/data/load-testing/optimized/250000eps-{summary.txt,results.csv,snapshots.csv}`
- `measurements/data/load-testing/{baseline,optimized}/250000eps-sched-results.csv`
- `measurements/traces/load-testing/250000eps-sched.dat`
- `measurements/traces/load-testing/250000eps-optimized-sched.dat`
- `measurements/traces/load-testing/250000eps-optimized-sched.txt`

