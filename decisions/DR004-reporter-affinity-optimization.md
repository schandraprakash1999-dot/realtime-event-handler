# DR004 — Reporter CPU affinity optimization

**Date:** 2026-12-15  
**Status:** Experimentally evaluated; conditional adoption on Raspberry Pi 5

## Context

At a target rate of 250,000 simulated events/s, the baseline scheduler trace revealed a maximum reaction latency of 521.556 µs. Handler and Reporter share a statistics mutex configured to request priority inheritance. Reporter shares CPU 1 with the higher-priority Generator. If Reporter is preempted while holding the mutex, Handler can be delayed indirectly.

## Alternatives

| Alternative | Advantages | Disadvantages |
|---|---|---|
| Keep Reporter on CPU 1 | No changes; portable to two-core VM | Generator can interfere with Reporter |
| Move Reporter to CPU 3 | Separates Reporter from Generator; minimal code change | Requires an available fourth CPU; OS interference remains possible |
| Replace shared statistics mutex with a lock-free snapshot design | Could remove this blocking dependency | More complex consistency and memory-ordering requirements |
| Increase Reporter priority | May shorten mutex hold delays | Could interfere with event generation; changes priority model |

## Decision and hypothesis

Evaluate Reporter on CPU 3, preserving all other worker affinities, priorities, queues and synchronization. The hypothesis is that separating Reporter from Generator reduces mutex-related latency spikes. Throughput improvement is possible but not guaranteed.

| Worker | FIFO priority | Baseline CPU | Modified CPU |
|---|---:|---:|---:|
| Detection | 80 | 0 | 0 |
| Generator | 70 | 1 | 1 |
| Handler | 60 | 0 | 0 |
| Reporter | 10 | 1 | 3 |

CPU 2 has no assigned worker in this experiment. This is separate from DR003's Handler-affinity experiment.

## Implementation

In `src/main.c`, replace the Reporter affinity argument `config.cpu_generator` with `3` in `thread_start(reporter_thread, 10, ...)`. No mutex or priority change is required. This hardcoded affinity is a Pi-specific experimental change; a configurable Reporter CPU is recommended for portability.

## Evidence

The baseline trace shows Handler sleeping at 9774.696040 and waking at 9774.696516, then executing at 9774.696517. Reporter was observed at inherited internal priority 39 and was repeatedly preempted by Generator (29). Reporter woke Handler and returned to internal priority 89. Together with the source code, this supports a shared-mutex dependency. The trace does not directly identify the mutex address.

The modified trace shows Reporter switching in on CPU 3 at 10440.490446, 10441.490445 and 10442.490439, with internal priority 89. The search for Reporter at priority 39 returned no matches.

| Metric | Baseline traced | Modified traced |
|---|---:|---:|
| Recorded events (2 s) | 343841 | 384343 |
| Mean (µs) | 5.509 | 5.347 |
| P99 (µs) | 9.889 | 8.889 |
| Maximum (µs) | 521.556 | 57.740 |

Maximum observed latency decreased by 88.93% in the traced comparison.

In untraced 60-second tests, maximum latency was 139.740 and 254.555 µs in the two baseline runs, versus 221.741 µs after modification. Target achievement was 96.570%, 97.911% and 97.242%, respectively. All three runs had zero queue drops and zero unrecorded results.

## Consequences and conclusion

The change reduces the observed traced latency spike, but consistent untraced improvement is not established. The proposed 99% throughput criterion remains unmet. Retain the change as a Pi-specific candidate, not as a proven general performance improvement. Repeat controlled runs and investigate Generator release overhead separately. Trace overhead, unequal event counts and limited repetitions restrict causal conclusions.

## Supporting evidence

- `src/main.c`, `src/threads.c`, `decisions/DR001-synchronization.md`, `decisions/DR002-scheduling.md`
- `measurements/04-pi5-load-testing.md`
- `measurements/05-pi5-trace-analysis.md`
- `measurements/06-pi5-optimization-evaluation.md`

