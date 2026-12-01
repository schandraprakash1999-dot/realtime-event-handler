# 10-minute presentation: Deferred event handling

## Slide 1 — Problem and objective (1 minute)
- Events arrive every 1–10 ms.
- Detection must do as little as possible.
- Deferred handler processes events and updates statistics.
- Goal: measure reaction latency and event loss.

## Slide 2 — Architecture (1 minute)
- Generator simulates an external event source.
- Detection receives an event and signals the handler.
- Handler updates statistics.
- Reporter snapshots statistics once per second.
- Two SPSC queues preserve event records and timestamps.

## Slide 3 — Synchronization decisions (1.5 minutes)
- Counting semaphore rather than binary semaphore: retain multiple pending
  notifications.
- Queue stores timestamp and sensor value; semaphore does not.
- Fixed-size queue avoids allocation in time-critical threads.
- Mutex protects statistics; detection does not use it.
- Priority inheritance is enabled where supported.

## Slide 4 — Scheduling model (1 minute)
- PREEMPT_RT Linux VM, at least two vCPUs.
- FIFO priorities: detection 80, generator 70, handler 60, reporter 10,
  main 1.
- CPU affinity separates generator/reporter from detection/handler.
- `chrt -p` verifies actual runtime scheduling.

## Slide 5 — Measurement method (1 minute)
- At least 60 seconds per condition.
- Fixed PRNG seed and identical event workload.
- Baseline: SCHED_FIFO.
- Comparison: SCHED_OTHER.
- Host and VM configuration recorded.

## Slide 6 — Results (1.5 minutes)
Insert actual values from the two measurement sheets:
- handled events and queue drops;
- mean, median, p95, p99 and maximum latency;
- compare FIFO and OTHER;
- discuss outliers and host interference.
Do not invent or estimate results before running the experiments.

## Slide 7 — Conclusion and limitations (1 minute)
- State whether the hypotheses were supported.
- Explain whether events were lost.
- Explain that measured latency includes queueing and scheduling.
- This is a pthread simulation, not a hardware ISR implementation.
- On actual FreeRTOS/Zephyr hardware, ISR-safe notification primitives
  replace the POSIX semaphore boundary; no normal mutex is used in an ISR.

## Slide 8 — Questions (1 minute)
Be ready to explain:
- Why counting rather than binary semaphore?
- Why does a semaphore need a queue beside it?
- Why does detection not lock the statistics mutex?
- What happens when a queue is full?
- What does priority inheritance solve?
- Why can a VM produce latency outliers?
