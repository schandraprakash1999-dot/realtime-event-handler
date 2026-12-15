# DR003 – CPU Affinity Optimization

**Status:** Accepted for Raspberry Pi 5, pending controlled validation  
**Date:** 2026-12-15  
**Platform:** Raspberry Pi 5  
**Kernel:** Linux 6.18.65+rpt-rpi-v8-rt (PREEMPT_RT)

## 1. Context and Problem

The real-time event-handling system uses four POSIX threads: Generator, Detection, Handler and Reporter. Communication between the time-critical threads is implemented using counting semaphores and fixed-capacity SPSC ring buffers.

In the original implementation, Detection and Handler were assigned to CPU 0 with SCHED_FIFO priorities of 80 and 60, respectively.

Kernel trace analysis revealed that when Detection wakes Handler, Handler becomes runnable but must wait while the higher-priority Detection thread continues executing on the same CPU.

This scheduling dependency introduces additional reaction latency.

The Raspberry Pi 5 provides four CPU cores, creating an opportunity to improve responsiveness through CPU affinity optimization.

## 2. Decision Objectives

- Reduce Handler wake-up-to-execution delay.
- Reduce mean and maximum reaction latency.
- Reduce scheduling-delay variation.
- Preserve the existing fixed-priority scheduling policy.
- Maintain the existing synchronization mechanisms and deferred processing architecture.

## 3. Considered Alternatives

| Alternative | Advantages | Disadvantages |
|---|---|---|
| A: Keep Handler on CPU 0 | Simple, portable, good cache locality | Scheduling dependency between Detection and Handler |
| B: Move Handler to CPU 1 | Independent execution from Detection; compatible with two-core systems | Competition with Generator and Reporter |
| C: Move Handler to CPU 2 | Reduced application-thread competition and independent execution | Requires an additional CPU core and inter-core communication |

Option C was selected because CPU 2 has no other explicitly assigned application worker thread. This allows Detection and Handler to execute independently without introducing competition with Generator.

## 4. Decision and Task Model

Handler is reassigned from CPU 0 to CPU 2. All thread priorities and synchronization mechanisms remain unchanged.

| Thread | Scheduling policy | Priority | Original CPU | Optimized CPU |
|---|---|---:|---|---|
| Detection | SCHED_FIFO | 80 | CPU 0 | CPU 0 |
| Generator | SCHED_FIFO | 70 | CPU 1 | CPU 1 |
| Handler | SCHED_FIFO | 60 | CPU 0 | CPU 2 |
| Reporter | SCHED_FIFO | 10 | CPU 1 | CPU 1 |
| Main | SCHED_FIFO | 1 | Unpinned | Unpinned |

CPU 3 remains available for operating-system activity and other tasks.

## 5. Implementation

The modification was implemented in `src/main.c`.

Original implementation:

```c
!thread_start(handler_thread, 60, config.cpu_processing,
```

Optimized implementation:

```c
!thread_start(handler_thread, 60, 2,
```

Only the CPU assignment of Handler was modified. Counting semaphores, SPSC ring buffers, the statistics mutex and event-processing logic remain unchanged.

The hardcoded CPU assignment is specific to the Raspberry Pi 5 experiment.

## 6. Kernel Trace Analysis

Kernel traces were recorded using `trace-cmd` and inspected using KernelShark.

The following kernel events were used:

- `sched:sched_wakeup`
- `sched:sched_switch`
- `irq:irq_handler_entry`
- `irq:irq_handler_exit`

Handler scheduling delay is calculated as:

Scheduling delay = Switch-in timestamp − Wake-up timestamp

### 6.1 Before Optimization

The baseline trace contains the following scheduler events:

```text
Detection-3110 [000] 1562.233437:
sched_wakeup: Handler:3109 [39] CPU:000

Detection-3110 [000] 1562.233442:
sched_switch: Detection:3110 [19] S ==> Handler:3109 [39]
```

Calculation:

Scheduling delay = 5 µs

Detection wakes Handler on CPU 0. Because Detection has a higher priority, Handler cannot immediately execute. Handler starts executing when Detection enters the sleeping state.

The maximum scheduling delay observed in the analyzed baseline trace was 6 µs.

### 6.2 After Optimization

The optimized trace contains the following scheduler events:

```text
Detection-2125 [000] 1628.192052:
sched_wakeup: Handler:2124 [39] CPU:002

<idle>-0 [002] 1628.192054:
sched_switch: swapper/2:0 [120] R ==> Handler:2124 [39]
```

Calculation:

Scheduling delay = 2 µs

Detection wakes Handler from CPU 0, while Handler executes on CPU 2. CPU 2 switches directly from its idle task to Handler.

Handler no longer needs to wait for Detection to release CPU 0.

The maximum scheduling delay observed in the analyzed optimized trace was 4 µs.

## 7. Complete Kernel Trace Evaluation

Both complete trace files were processed using `analyze_trace.py`. The script matches Detection-to-Handler wake-up events with the corresponding Handler switch-in events.

All timing values are in microseconds.

| Metric | Baseline | Optimized | Reduction |
|---|---:|---:|---:|
| Mean | 3.929 | 2.183 | 44.44% |
| Median | 4.000 | 2.000 | 50.00% |
| P95 | 5.350 | 3.000 | 43.93% |
| P99 | 5.870 | 4.000 | 31.86% |
| Minimum | 2.000 | 1.000 | 50.00% |
| Maximum | 6.000 | 4.000 | 33.33% |
| Standard deviation | 0.961 | 0.680 | 29.24% |
| Matched events | 14 | 262 | — |
| Unmatched wakes | 0 | 0 | — |
| Handler CPU | CPU 0 | CPU 2 | — |

The CPU distribution confirms that all matched baseline Handler activations executed on CPU 0, while all matched optimized activations executed on CPU 2.

The mean scheduling delay decreased by approximately 44.44%. The reduction in standard deviation also indicates lower observed scheduling-delay variation.

## 8. Application-Level Evaluation

The GPIO implementation was evaluated before and after the CPU affinity modification.

### Experimental Configuration

| Parameter | Configuration |
|---|---|
| Hardware | Raspberry Pi 5 |
| CPU cores | 4 |
| Kernel | PREEMPT_RT |
| Scheduling policy | SCHED_FIFO |
| Run duration | 60 seconds |
| Operating mode | GPIO |
| GPIO library | libgpiod 2.2.1 |
| GPIO input | GPIO 17 |
| GPIO output | GPIO 27 |
| Event source | Manual button presses |

### Reaction Latency Results

All latency values are in microseconds.

| Metric | Baseline | Optimized | Reduction |
|---|---:|---:|---:|
| Mean | 22.570 | 19.757 | 12.46% |
| Median | 23.064 | 19.074 | 17.30% |
| P95 | 31.537 | 28.283 | 10.32% |
| P99 | 47.769 | 42.598 | 10.83% |
| Minimum | 9.130 | 9.833 | -7.70% |
| Maximum | 64.444 | 46.537 | 27.79% |
| Handled events | 126 | 432 | — |

The optimized implementation achieved lower mean, median, P95, P99 and maximum observed reaction latency. However, the minimum latency increased slightly.

The different handled-event counts result from manually generated GPIO workloads and must not be interpreted as a throughput improvement.

Scheduling delay represents only one component of the complete application reaction latency.

## 9. Consequences

### Positive Consequences

- Mean scheduling delay reduced by 44.44%.
- Maximum observed scheduling delay reduced by 33.33%.
- Scheduling-delay standard deviation reduced by 29.24%.
- Mean application reaction latency reduced by 12.46%.
- Maximum observed application reaction latency reduced by 27.79%.
- Reduced direct scheduling dependency between Detection and Handler.

### Negative Consequences

- Additional inter-core communication and potential cache synchronization overhead.
- Reduced portability to systems with fewer than three CPU cores.
- Increased dependency on CPU affinity configuration.
- Possible interference from operating-system tasks and interrupts on CPU 2.

## 10. Limitations and Further Validation

The results demonstrate an improvement under the tested conditions. However, the following limitations remain:

- GPIO events were generated manually with unequal event counts.
- The baseline trace contains only 14 matched events compared with 262 optimized events.
- The trace recorder introduces measurement overhead.
- Displayed trace timestamps have microsecond resolution.
- Optimized queue-drop counts require verification.
- GPIO reaction latency is measured using software timestamps rather than external measurement equipment.
- CPU 2 is not isolated from operating-system tasks and interrupts.
- The observed maximum latency does not represent a guaranteed worst-case bound.

Further load testing is required to identify the system's performance limit. Both configurations must then be evaluated under identical controlled workloads near the failure point.

## 11. Conclusion

The CPU affinity modification reduces direct scheduling competition between Detection and Handler by assigning them to separate CPU cores.

Kernel trace analysis showed that the mean Handler scheduling delay decreased from 3.929 µs to 2.183 µs. Application-level evaluation showed that mean reaction latency decreased from 22.570 µs to 19.757 µs.

The results support the selected design and demonstrate improved observed real-time responsiveness on the Raspberry Pi 5.

Option C is accepted for the current Raspberry Pi 5 implementation, pending controlled validation under increasing load.

## 12. Supporting Evidence

- `decisions/DR001-synchronization.md`
- `decisions/DR002-scheduling.md`
- `src/main.c`
- `analyze_trace.py`
- `measurements/trace-comparison.txt`
- `measurements/traces/pi5-gpio-fifo-trace.dat`
- `measurements/traces/pi5-gpio-optimized-trace.dat`
- `measurements/data/pi-gpio-fifo-results.csv`
- `measurements/data/pi-gpio-optimized-results.csv`
