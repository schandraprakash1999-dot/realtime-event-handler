# Measurement 04 — Raspberry Pi 5 progressive load testing

## Objective and hypotheses

Identify the tested load at which the simulated event pipeline can no longer sustain its requested event rate. H1: nominal loads cause no queue overflow. H2: increasing load may increase latency. H3: sufficiently high load causes queue overflow or generation-rate shortfall. H4: affinity changes may improve high-load behavior. This sheet consolidates completed experiments; the timing of the original hypothesis commit has not been verified.

## Configuration and method

Raspberry Pi 5, four CPUs, PREEMPT_RT `6.18.65+rpt-rpi-v8-rt`, C11/POSIX threads, SCHED_FIFO, seed 123456789, 60 seconds per run. Generator and Reporter on CPU 1; Detection and Handler on CPU 0. Priorities 70, 10, 80 and 60 respectively. Fixed intervals use absolute CLOCK_MONOTONIC sleeps. Queue capacity 65536; result capacity increased during the campaign to accommodate high event counts (25 million for the highest loads). No tracing during these measurements.

Proposed experimental acceptance criterion: zero queue drops and at least 99% of target generation rate. This is a study criterion, not a separately verified assignment deadline. All recorded events must be retained for full latency analysis.

Example command for 250000 events/s:

```bash
sudo ./event_handler --mode simulated --duration 60 --seed 123456789 \
  --policy fifo --cpu-generator 1 --cpu-processing 0 --cpu-handler 0 \
  --interval-us 4
```

## Results

All latency values in µs. All runs reported zero queue drops and zero unrecorded results. Target achievement is calculated from event count / configured duration / nominal target. The 6 µs interval corresponds to approximately 166667 events/s.

| Target events/s | Interval µs | Recorded | Mean | Median | P95 | P99 | Min | Max | Outcome |
|---:|---:|---:|---:|---:|---:|---:|---:|---:|---|
| 100 | 10000 | 6001 | 7.261 | 6.926 | 9.259 | 13.408 | 6.111 | 35.982 | PASS |
| 200 | 5000 | 12001 | 6.832 | 6.667 | 7.908 | 12.148 | 5.723 | 35.426 | PASS |
| 500 | 2000 | 30001 | 6.283 | 6.074 | 6.870 | 10.778 | 5.426 | 36.038 | PASS |
| 1000 | 1000 | 60001 | 6.121 | 5.908 | 6.741 | 8.555 | 5.389 | 32.926 | PASS |
| 2000 | 500 | 120001 | 5.942 | 5.815 | 6.648 | 7.149 | 4.908 | 30.889 | PASS |
| 5000 | 200 | 300001 | 5.824 | 5.778 | 6.111 | 6.704 | 5.074 | 26.426 | PASS |
| 10000 | 100 | 600001 | 5.791 | 5.833 | 6.019 | 6.592 | 4.907 | 31.445 | PASS |
| 20000 | 50 | 1200001 | 5.473 | 5.445 | 5.593 | 6.037 | 4.426 | 27.871 | PASS |
| 50000 | 20 | 3000001 | 5.204 | 5.203 | 5.333 | 5.518 | 4.241 | 66.166 | PASS |
| 100000 | 10 | 6000001 | 4.583 | 4.630 | 4.759 | 5.000 | 1.944 | 57.000 | PASS |
| 125000 | 8 | 7500001 | 3.787 | 3.759 | 3.852 | 4.648 | 1.722 | 64.351 | PASS |
| 166667 | 6 | 10000002 | 3.875 | 3.870 | 3.945 | 4.019 | 1.648 | 63.389 | PASS |
| 200000 | 5 | 12000001 | 3.756 | 3.741 | 3.834 | 4.130 | 1.648 | 64.926 | PASS |
| 250000 | 4 | 14485565 | 4.032 | 3.888 | 4.760 | 6.371 | 1.537 | 139.740 | **FAIL** |
| 250000-repeat | 4 | 14686582 | 3.981 | 3.945 | 4.166 | 4.296 | 1.612 | 254.555 | **FAIL** |

## Failure point

Highest tested passing rate: 200000 events/s (5 µs). First tested failing rate: 250000 events/s (4 µs). The exact threshold is not established.

| Run | Actual events/s | Target achieved | Nominal event shortfall |
|---|---:|---:|---:|
| 250000 baseline | 241426.083 | 96.570% | 514435 |
| 250000 repeat | 244776.367 | 97.911% | 313418 |

Both failures are generation-rate shortfalls, not queue losses. All generated events were processed. The generation count is inferred from handled events plus queue drops after draining.

## Interpretation and limitations

H1 and H3 are supported in the tested conditions. H2 is not supported as a general monotonic trend: typical latency decreases over much of the sweep, but tail latency increases near the limit. The cause of the throughput failure is not established. Absolute sleeps may cause catch-up bursts, and reaction latency starts at actual event generation rather than scheduled release. The configured duration is used to estimate rates. Simulated tests do not represent physical GPIO interrupt throughput. Observed maxima are not guaranteed worst-case bounds. H4 is evaluated in Measurement 06.

## Raw data

`measurements/data/load-testing/baseline/` contains the rate-labelled summary, results and snapshots files, including `250000eps-repeat-*`. Preserve raw data separately if files exceed repository hosting limits.

