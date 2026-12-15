# Measurement 05 — Near-limit kernel trace analysis

## Objective

Investigate scheduling and blocking near the first tested failing load of 250000 events/s. Hypothesis: scheduling overhead and shared-resource interference may contribute to latency spikes. The analysis is retrospective and does not establish the cause of the untraced generation-rate shortfall.

## Trace procedure

Use the baseline affinity and FIFO priorities from Measurement 04. An initial five-second trace including scheduler, IRQ and high-resolution timer events reported 4852074 lost trace records on CPU 1. It is unsuitable for complete event reconstruction. Trace record loss is distinct from application event loss.

Retry with scheduler events only:

```bash
sudo trace-cmd record -o measurements/traces/load-testing/250000eps-sched.dat \
  -C mono -b 131072 -e sched:sched_switch -e sched:sched_wakeup \
  -- ./event_handler --mode simulated --duration 2 --seed 123456789 \
  --policy fifo --cpu-generator 1 --cpu-processing 0 --cpu-handler 0 --interval-us 4
```

Export with `trace-cmd report -i measurements/traces/load-testing/250000eps-sched.dat`. The lost/missed-record search returned no matches for the retry. This is not an absolute guarantee of trace completeness. The mono clock permits comparison with application monotonic timestamps, subject to trace timestamp precision.

## Worst recorded event

| Field | Value |
|---|---|
| Sequence | 169411 |
| Event timestamp | 9774.696002516 s |
| Reaction timestamp | 9774.696524072 s |
| Reaction latency | 521.556 µs |
| Recorded events in run | 343841 |

## Trace timeline

The following is a condensed timeline of observed scheduler records, not a verbatim full trace.

| Timestamp (s) | CPU | Observation |
|---|---:|---|
| 9774.696034 | 1 | Reporter (inherited priority 39) switched out to Generator (29) |
| 9774.696040 | 0 | Handler (39) switched out sleeping to idle |
| 9774.696042–9774.696508 | 0 | Detection and idle repeatedly alternate; Handler does not execute |
| 9774.696507 | 1 | Generator switches out sleeping to Reporter (39) |
| 9774.696516 | 1 | Reporter wakes Handler on CPU 0 |
| 9774.696517 | 0 | Idle switches to Handler |
| 9774.696517 | 1 | Reporter observed back at normal priority 89 |
| 9774.696520 | 0 | Handler preempted by Detection |
| 9774.696522 | 0 | Detection switches back to Handler |
| 9774.696524072 | 0 | Application reaction timestamp |

Handler is off CPU for approximately 477 µs, including approximately 476 µs before wakeup and 1 µs runnable-to-running delay. The off-CPU interval accounts for about 91.46% of the worst event's latency window.

## Explanation

Linux internal priorities 19, 29, 39 and 89 correspond to FIFO priorities 80, 70, 60 and 10. Lower internal numbers indicate higher priority. Source inspection confirms Handler and Reporter both lock `statistics_mutex`; Reporter copies statistics while holding it, and Handler updates statistics under it. The mutex initialization requests PTHREAD_PRIO_INHERIT.

The observed Reporter boost, repeated Generator preemptions, Handler wakeup by Reporter and restoration of Reporter priority strongly support a cross-core mutex dependency. Priority inheritance raises Reporter to Handler's priority but does not prevent preemption by the higher-priority Generator. CPU 0 is frequently idle during the Handler gap, so CPU 0 contention alone cannot explain the delay.

Handler records reaction latency before updating statistics. Therefore, a mutex wait during an earlier event can delay a subsequent event in the queue. Without per-event stage markers or mutex-address tracing, the entire 477 µs interval cannot be attributed directly to event 169411's own mutex acquisition.

## Trace overhead and scope

The two-second baseline trace recorded 343841 events, equivalent to 171920.5 recorded events/s, versus approximately 241426–244776 events/s in the untraced 60-second baseline runs. The difference is consistent with substantial tracing overhead, but different run lengths prevent a controlled overhead estimate. IRQ and timer events were omitted from the retry, so their contribution cannot be reconstructed. Frequent Generator sleep/wakeup activity suggests a separate possible throughput bottleneck; it is not proven.

## Improvement motivated by trace

Move Reporter from CPU 1 to CPU 3, leaving other affinities and priorities unchanged. Evaluate with the same traced and untraced configurations (DR004 and Measurement 06).

## Evidence files

- `measurements/traces/load-testing/250000eps-sched.dat`
- `measurements/traces/load-testing/250000eps-sched.txt`
- `measurements/traces/load-testing/worst-case-trace.txt`
- `measurements/data/load-testing/baseline/250000eps-sched-results.csv`

For the final report, open the DAT file in KernelShark and capture CPU 0 and CPU 1 around 9774.695902516–9774.696624072 s. A screenshot is not included in this sheet.

