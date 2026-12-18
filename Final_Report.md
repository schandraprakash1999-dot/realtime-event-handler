# Real-Time Event Handling with Deferred Processing

Final report — Real-Time Programming
Chandraprakash Sureshprasad Sharma | SRH University
Matriculation number: 100008919 | December 2026

### Abstract

This project implements a deferred event-processing pipeline in C11 on Linux using POSIX threads, fixed-capacity queues and priority-based scheduling. The design was evaluated first with simulated events in a virtual machine and then on a Raspberry Pi 5 with PREEMPT_RT and a physical GPIO button/LED path. The Raspberry Pi handled a tested 200,000 simulated events/s, but failed a chosen 99% target-rate criterion at 250,000 events/s. A near-limit scheduler trace suggested shared-statistics mutex blocking; moving the Reporter to CPU 3 reduced the observed traced maximum latency from 521.556 to 57.740 µs. The same change did not establish a repeatable improvement in untraced throughput. The report distinguishes these findings from a guaranteed timing bound.

## 1 Problem and requirements

The variant is deferred event handling: incoming events must be accepted and forwarded promptly while a separate task performs a reaction. A low-priority reporting task collects measurements without making detection responsible for reporting. The two event sources are simulated sensor values and physical falling edges on GPIO17, with an LED reaction on GPIO27.

| **Requirement**                | **Evaluation criterion**                                                              |
|--------------------------------|---------------------------------------------------------------------------------------|
| Nominal workload               | Generate simulated events at random 1–10 ms intervals; run for 60 s.                  |
| Deferred processing            | Detection transfers records; Handler performs the reaction.                           |
| Scheduling and synchronization | Explicit FIFO priorities; count notifications and overflow; protect statistics.       |
| Reaction measurement           | Record mean, median, P95, P99, minimum and maximum latency.                           |
| Progressive load               | Zero application queue drops and ≥99% requested generation rate; retain all results.  |
| Hardware and comparison        | Real GPIO input/output; compare FIFO and OTHER; trace near limit and test one change. |

No numerical reaction deadline or prescribed loss threshold was supplied. The zero-drop and 99% criteria are experimental acceptance rules, not an assignment-specified hard deadline. The observed maximum is a sample statistic only.

## 2 State of the art

### 2.1 Linux real-time execution

PREEMPT_RT aims to shorten scheduling delays by making more kernel code preemptible, changing relevant locking implementations and threading most interrupts. A few low-level paths remain non-preemptible. A real-time Linux kernel therefore improves responsiveness but cannot alone guarantee that a particular userspace job will meet a deadline.[^1]

Linux SCHED_FIFO is a static-priority scheduling policy: a higher-priority runnable thread can preempt lower-priority execution on the relevant CPU; an equal-priority FIFO task is not time-sliced by the FIFO policy. In contrast, SCHED_OTHER uses ordinary time sharing. This makes the priority relationship between Detection, Handler and Reporter explicit, but an overloaded high-priority thread can delay another thread.[^2]

### 2.2 Event communication and resource ownership

A POSIX counting semaphore maintains a non-negative count. Posting increments it, and waiting consumes a count or blocks when none is available. The project keeps the event payload in a ring buffer and uses a semaphore only to signal successful insertion. This permits multiple pending events and avoids active waiting when the queue is empty.[^3]

Each queue has one producer and one consumer. Atomic head and tail indices enable communication without a queue mutex, provided the memory-ordering rules publish records before the corresponding index update. The statistics structure, unlike either queue, is shared by Handler and Reporter and requires mutual exclusion. Priority inheritance can temporarily boost a lock owner to the waiting task’s priority, but does not prevent an even higher-priority task from preempting that owner.

### 2.3 Hardware event timestamps

libgpiod supports edge direction and a monotonic event clock. GPIO mode uses a falling-edge input with pull-up bias; the timestamp retrieved from the event is in the same time domain as the application’s reaction timestamp.[^4]

These concepts motivate the selected architecture rather than prove its performance. Queue occupancy, scheduler delays and reaction latency still have to be measured with the actual application and workload.

## 3 Design

### 3.1 Task model and event flow

The pipeline has four worker threads plus Main. A timestamped event travels through two single-producer/single-consumer (SPSC) queues. Detection does not acquire the statistics mutex. The separation preserves the distinction between urgent reception and deferred work.

| **Stage** | **Action / trigger**                                       | **Data or output**                             |
|-----------|------------------------------------------------------------|------------------------------------------------|
| Generator | Random or fixed simulated release; blocking GPIO edge wait | Sequence, event timestamp, value → queue 1     |
| Detection | Wait on generator_sem; pop and forward                     | Queue 2; post handler_sem                      |
| Handler   | Wait on handler_sem; react and timestamp                   | LED toggle in GPIO mode; result and statistics |
| Reporter  | Periodic 1 s wakeup; copy statistics                       | RAM snapshot                                   |
| Main      | Initialize; run; stop and join workers                     | Write CSV after shutdown                       |

Table 1. Task model, common to VM and Raspberry Pi.

```mermaid
flowchart TD
    SIM["Simulated source: random or fixed interval"] --> G["Generator — priority 70, CPU 1"]
    GPIO["GPIO17 falling edge: kernel timestamp"] --> G
    G --> Q1["Generator SPSC queue"]
    G -. "sem_post(generator_sem)" .-> D["Detection — priority 80, CPU 0"]
    Q1 --> D
    D --> Q2["Handler SPSC queue"]
    D -. "sem_post(handler_sem)" .-> H["Handler — priority 60, CPU 0"]
    Q2 --> H
    H --> REACT["Reaction: toggle GPIO27 in GPIO mode"]
    REACT --> TIME["Record reaction timestamp and result"]
    TIME --> S["Shared statistics — priority-inheritance mutex"]
    R["Reporter — priority 10, CPU 1; once per second"] --> S
    S --> R
    R --> SNAP["RAM snapshots"]
    TIME --> RES["RAM event results"]
    RES --> CSV["Main: CSV files after shutdown"]
    SNAP --> CSV
```

**Figure 1. Baseline architecture and communication.** Solid arrows represent the data or processing path; dashed arrows represent semaphore notifications. CPU numbers and priorities are for the unoptimized FIFO configuration.

The Generator publishes a complete event record before posting its semaphore. Detection wakes, reads the record and forwards it to the second queue; it does not depend on the Reporter or statistics mutex. Handler timestamps the reaction and then updates statistics. Reporter copies these statistics periodically, outside the main event-transfer path, but it shares the mutex with Handler. Therefore a delay in reporting can still indirectly delay later Handler reactions. Main writes the accumulated records and snapshots after the timed run rather than performing disk I/O for every event.

In simulated mode the sensor value follows a 0.5 Hz sine wave with pseudorandom noise. Each Generator owns its xorshift state, seeded with 123456789 for controlled tests. Random delays are 1–10 ms; later load experiments use an absolute CLOCK_MONOTONIC release sequence. In GPIO mode, Generator waits for an edge for up to 100 ms; a timeout wakes it only to check termination. The digital event has value 1.0, not an analogue reading.

### 3.2 Scheduling model

| **Task**  | **FIFO priority** | **VM / Pi baseline** | **DR003 GPIO** | **DR004 load** |
|-----------|-------------------|----------------------|----------------|----------------|
| Detection | 80                | 0                    | 0              | 0              |
| Generator | 70                | 1                    | 1              | 1              |
| Handler   | 60                | 0                    | 2              | 0              |
| Reporter  | 10                | 1                    | 1              | 3              |
| Main      | 1                 | Not assumed pinned   | —              | —              |

Table 2. CPU numbers and priorities. The source does not explicitly pin Main in the supplied Pi revision; the VM presentation reports CPU 0.

Detection and Generator outrank Handler; Reporter is less urgent. The VM has two vCPUs, while the Pi has four physical cores. The extra cores permit separate affinity experiments. DR003 and DR004 were not combined.

### 3.3 Decision records

| **Decision** | **Choice and reason**                                                                                                          | **Cost / trade-off**                                                   |
|--------------|--------------------------------------------------------------------------------------------------------------------------------|------------------------------------------------------------------------|
| [DR001](https://github.com/schandraprakash1999-dot/realtime-event-handler/blob/load-testing/decisions/DR001-synchronization.md) | Two SPSC queues, counting semaphores; priority-inheritance statistics mutex. Preserve records and avoid a detection-side lock. | Bounded capacity; shared-statistics mutex can still block.             |
| [DR002](https://github.com/schandraprakash1999-dot/realtime-event-handler/blob/load-testing/decisions/DR002-scheduling.md) | SCHED_FIFO with explicit priorities and affinity, with OTHER as comparison.                                                    | Privileged policy; starvation and kernel interference remain possible. |
| [DR003](https://github.com/schandraprakash1999-dot/realtime-event-handler/blob/load-testing/decisions/DR003-cpu-affinity-optimization.md) | Move Handler from CPU 0 to CPU 2 for GPIO; allow Detection and Handler to run separately.                                      | Cross-core wakeups and cache traffic; manual-input comparison.         |
| [DR004](https://github.com/schandraprakash1999-dot/realtime-event-handler/blob/load-testing/decisions/DR004-reporter-affinity-optimization.md) | Move Reporter from CPU 1 to CPU 3; avoid competition with Generator when Reporter owns the lock.                               | Pi-specific hardcoded CPU; untraced improvement not established.       |

The complete decision records are linked in the table above. See also the [decision-record directory](https://github.com/schandraprakash1999-dot/realtime-event-handler/tree/load-testing/decisions).

### 3.4 Measurement definitions

Reaction latency is (t_reaction − t_event)/1,000 in µs when both timestamps are in nanoseconds. In simulated mode the start is actual event creation, not the intended release; in GPIO mode it is the kernel-reported edge timestamp. The end timestamp is taken after the GPIO output call (or at the simulated handler reaction). It precedes the statistics update, so delays during that update may affect later events.

Two queue-overflow counters identify discarded application events. After queues drain, inferred generated events equal handled events plus both drop counters. Unrecorded results are handled events that exceed result storage. Actual event rate is inferred generated count divided by configured duration; achievement is actual rate divided by requested rate. For fixed period T in µs, target rate is 1,000,000/T. These measures distinguish events never generated on schedule from events actually dropped.

### 3.5 Experimental controls

Baseline tests used 60 s, the same nominal seed and CPU assignments. The Pi load branch used two arrays of 65,536 event slots and expanded the result buffer during the high-rate campaign; the later measurements retained all recorded results. Results and one-second snapshots were buffered in RAM and written after workers joined. The original source revision and final load-testing revision differ, so comparisons across phases are descriptive rather than single-factor tests.

The VM ran Ubuntu PREEMPT_RT with two vCPUs (GCC 15.2.0). The Pi ran Debian 13 / Raspberry Pi OS, kernel 6.18.65+rpt-rpi-v8-rt, GCC 14.2.0 and libgpiod 2.2.1. Exact Pi run timestamps and independent policy checks were not documented for the original baseline sheets.

## 4 Evaluation

### 4.1 Simulated workload on VM and Pi

| **Run**  | **Events** | **Mean** | **Median** | **P95** | **P99** | **Min** | **Max**  |
|----------|------------|----------|------------|---------|---------|---------|----------|
| VM FIFO  | 9,545      | 266.226  | 248.850    | 481.593 | 658.307 | 10.841  | 1539.184 |
| VM OTHER | 9,419      | 312.804  | 287.876    | 580.808 | 927.895 | 8.293   | 3383.063 |
| Pi FIFO  | 10,859     | 6.846    | 6.889      | 7.370   | 11.315  | 5.648   | 34.075   |
| Pi OTHER | 10,754     | 8.788    | 8.778      | 9.593   | 13.889  | 6.796   | 78.130   |

Table 3. Simulated baseline results; latency in µs. VM FIFO P99 is approximate. All four runs recorded zero application queue drops.

FIFO reduced the VM mean from 312.804 to 266.226 µs (14.9%) and the maximum from 3,383.063 to 1,539.184 µs (54.5%). On the Pi, mean latency fell from 8.788 to 6.846 µs (22.1%) and maximum from 78.130 to 34.075 µs (56.4%). These are observed single-run comparisons, not confidence intervals. The Pi’s much lower latency is consistent with the absence of a guest scheduling layer, although hardware, kernel and environment also differ.

![Figure 2. Simulated workload: FIFO versus OTHER on the VM and Raspberry Pi.](figures/01_simulated_scheduling.png)

**Figure 2. Simulated workload: FIFO versus OTHER on the VM and Raspberry Pi.**

Lower bars represent faster reactions. Each panel has its own vertical scale because the VM latencies are much higher than the Pi latencies.

**Measurement sheets:** [Pi FIFO baseline](https://github.com/schandraprakash1999-dot/realtime-event-handler/blob/load-testing/measurements/01-pi5-fifo-baseline.md) · [Pi OTHER comparison](https://github.com/schandraprakash1999-dot/realtime-event-handler/blob/load-testing/measurements/02-pi5-other-comparison.md).

### 4.2 Physical GPIO experiment

| **Run**    | **Events** | **Mean** | **Median** | **P95** | **P99** | **Min** | **Max** |
|------------|------------|----------|------------|---------|---------|---------|---------|
| GPIO FIFO  | 126        | 22.570   | 23.064     | 31.537  | 47.769  | 9.130   | 64.444  |
| GPIO OTHER | 74         | 27.952   | 27.000     | 35.619  | 60.722  | 15.685  | 61.574  |

Table 4. GPIO software reaction latency (µs). Both runs recorded zero application queue drops.

GPIO17 was configured as input, pull-up, falling edge; GPIO27 drove an LED. The device was /dev/gpiochip0. The button was pressed manually during the 60-second run. The two policies therefore did not receive identical event counts or timing: FIFO handled 126 recorded events and OTHER handled 74.

FIFO reduced mean latency by 19.3% and P99 by 21.3%. However, its maximum was 64.444 µs versus 61.574 µs for OTHER. The data support lower typical latency for FIFO in these observations, not an improvement in every metric. Since manual stimulus was uncontrolled, the number of captured edges is not a throughput comparison or a count of physical presses.

The measured GPIO result is not electrical pin-to-pin delay. It begins at the kernel event timestamp and ends after the output call returns. A synchronized logic-analyzer measurement of input and output edges would provide an independent validation; no verified matched electrical dataset is available for this report.

![Figure 3. GPIO reaction latency under FIFO and OTHER.](figures/02_gpio_scheduling.png)

**Figure 3. GPIO reaction latency under FIFO and OTHER.**

FIFO has lower mean and percentile values, but its maximum is slightly higher. The input event counts differ because the button was pressed manually.

**Measurement sheets:** [GPIO FIFO baseline](https://github.com/schandraprakash1999-dot/realtime-event-handler/blob/load-testing/measurements/03-pi5-gpio-fifo-baseline.md) · [GPIO OTHER comparison](https://github.com/schandraprakash1999-dot/realtime-event-handler/blob/load-testing/measurements/04-pi5-gpio-other-comparison.md).

### Progressive load testing

The simulated event rate was gradually increased from 100 to 250,000 events/s. Each baseline run lasted 60 seconds under SCHED_FIFO with the same CPU affinity. A run passed if it achieved at least 99% of its requested event rate, with zero application queue drops and zero unrecorded results.

![Requested event rate versus achieved rate and latency](figures/03_load_curve.png)

**Figure 4. Load curve.** The horizontal axis shows the requested event rate on a logarithmic scale. The lower graph also uses a logarithmic latency scale.

- **Top graph — target achievement:** The system achieves approximately 100% of the requested rate up to 200,000 events/s. At 250,000 events/s, both runs fall below the dashed 99% acceptance line, reaching 96.570% and 97.911%.
- **Bottom graph — reaction latency:** P99 generally decreases as the load increases, while maximum latency rises near the limit. At 250,000 events/s, maximum latency reaches 139.740 µs and 254.555 µs in the two runs. This indicates occasional long delays despite low typical latency.
- The crosses indicate repeated measurements at 250,000 events/s (target achievement, maximum latency and P99).

| Requested events/s | Interval | Actual events/s | Achievement | Outcome |
|---:|---:|---:|---:|:---|
| 200,000 | 5 µs | 200,000.017 | 100.000% | PASS |
| 250,000 | 4 µs | 241,426.083 | 96.570% | FAIL |
| 250,000 (repeat) | 4 µs | 244,776.367 | 97.911% | FAIL |

```mermaid
flowchart LR
    T["Nominal target: 15,000,000 events"] --> G["Generated: 14,485,565"]
    G --> Q["Application queues: zero drops"]
    Q --> H["Handled: 14,485,565"]
    T -. "514,435 event shortfall" .-> SHORT["Throughput failure"]
```

**Figure 5. Event accounting at the first failing load.** The failure is caused by a generation-rate shortfall, not recorded queue overflow. Its underlying cause remains unproven.

The highest passing tested load was **200,000 events/s**, and the first failing tested load was **250,000 events/s**. The exact sustainable limit is not established. The full measurement table is available in Appendix B.

**Measurement sheet:** [Progressive load testing](https://github.com/schandraprakash1999-dot/realtime-event-handler/blob/load-testing/measurements/05-pi5-load-testing.md).

### Near-limit trace analysis

At 250,000 events/s, a five-second trace including scheduler, IRQ and high-resolution timer events reported 4,852,074 lost trace records on CPU 1. A two-second scheduler-only retry using trace-cmd, the mono clock, sched_switch and sched_wakeup yielded no lost/missed matches in the report check. It recorded 343,841 events. KernelShark can visualize the recorded schedule; the table below is reconstructed from the project’s trace excerpt.

Worst recorded event: sequence 169411; event time 9774.696002516 s; reaction time 9774.696524072 s; latency 521.556 µs.

| **Time from 9774.696000 (µs)** | **CPU** | **Observed schedule**                                                  |
|--------------------------------|---------|------------------------------------------------------------------------|
| 34                             | 1       | Reporter, boosted to internal priority 39, switches to Generator (29). |
| 40                             | 0       | Handler (39) switches out sleeping to idle.                            |
| 42–508                         | 0       | Detection and idle repeatedly alternate; no Handler execution.         |
| 507                            | 1       | Generator switches out sleeping to Reporter (39).                      |
| 516                            | 1       | Reporter wakes Handler on CPU 0.                                       |
| 517                            | 0 / 1   | Handler resumes; Reporter returns to priority 89.                      |
| 520–522                        | 0       | Detection preempts Handler, then returns to Handler.                   |
| 524.072                        | 0       | Application reaction timestamp.                                        |

Table 5. Condensed scheduler trace; internal priorities 19/29/39/89 correspond to FIFO 80/70/60/10. Lower internal values are higher priority.

Handler was off CPU for about 477 µs, sleeping for about 476 µs and runnable for about 1 µs. Source inspection shows that Handler and Reporter both lock statistics_mutex. The priority boost, wakeup by Reporter and return to normal priority strongly support a mutex dependency: priority inheritance raised Reporter to 60, but Generator at 70 could preempt it.

This likely delayed later queued events because Handler timestamps the reaction before updating statistics. It does not prove that the entire gap belongs to event 169411’s own lock acquisition. The scheduler-only retry omits IRQ/timer events, so the exact interrupt contribution cannot be reconstructed. Traced recorded rate (171,920.5/s) is far below the untraced rate; the differing run durations and trace overhead prevent a direct quantitative comparison.

![Figure 6. Condensed scheduler timeline around the worst observed reaction.](figures/05_trace_timeline.png)

**Figure 6. Condensed scheduler timeline around the worst observed reaction.**

The red duration shows that Handler is sleeping for approximately 476 µs; after being made runnable, it takes approximately 1 µs to resume. The diagram summarizes the recorded scheduling events, not direct observations of individual mutex operations.

**Measurement sheet:** [Kernel trace analysis](https://github.com/schandraprakash1999-dot/realtime-event-handler/blob/load-testing/measurements/06-pi5-trace-analysis.md).

### Trace-based improvement

### 4.3 DR003 — separating Handler and Detection

| **Run**   | **Events** | **Mean** | **Median** | **P95** | **P99** | **Min** | **Max** |
|-----------|------------|----------|------------|---------|---------|---------|---------|
| GPIO FIFO | 126        | 22.570   | 23.064     | 31.537  | 47.769  | 9.130   | 64.444  |
| GPIO CPU2 | 432        | 19.757   | 19.074     | 28.283  | 42.598  | 9.833   | 46.537  |

Moving Handler from CPU 0 to CPU 2 reduced the observed mean GPIO latency by 12.46%. Matched wakeup-to-execution delay decreased from 3.929 to 2.183 µs on average (14 versus 262 samples). The two manual-input runs had different event counts and cannot establish a controlled causal effect.

![Figure 7. DR003: GPIO reaction latency and Handler wake-up-to-execution delay.](figures/04_handler_affinity.png)

**Figure 7. DR003: GPIO reaction latency and Handler wake-up-to-execution delay.**

Both panels show lower observed latency with Handler on CPU 2. Wake-up-to-execution delay is only one part of total reaction latency; the event counts differ between runs.

**Decision:** [DR003 — Handler CPU affinity](https://github.com/schandraprakash1999-dot/realtime-event-handler/blob/load-testing/decisions/DR003-cpu-affinity-optimization.md).

### 4.4 DR004 — separating Reporter and Generator

The selected change moves Reporter to CPU 3 in src/main.c, while keeping Detector/Handler on CPU 0, Generator on CPU 1, and all priorities and synchronization unchanged. It removes their direct CPU competition when Reporter holds the shared-statistics lock. CPU 3 is not isolated from kernel or system tasks.

| **Run**       | **Events** | **Mean** | **Median** | **P95** | **P99** | **Min** | **Max** |
|---------------|------------|----------|------------|---------|---------|---------|---------|
| Baseline      | 343,841    | 5.509    | 5.352      | 6.704   | 9.889   | 2.018   | 521.556 |
| Reporter CPU3 | 384,343    | 5.347    | 5.222      | 5.926   | 8.889   | 2.019   | 57.740  |

Table 6. Two-second scheduler-only comparison; latency in µs.

The maximum decreased from 521.556 to 57.740 µs (88.93%). Reporter was observed running on CPU 3 at normal internal priority 89 in the optimized trace. The search for priority 39 returned no matches, which is not proof of no contention.

| **Run** | **Events** | **Mean** | **Median** | **P95** | **P99** | **Min** | **Max** |
|---------|------------|----------|------------|---------|---------|---------|---------|
| Base 1  | 14,485,565 | 4.032    | 3.888      | 4.760   | 6.371   | 1.537   | 139.740 |
| Base 2  | 14,686,582 | 3.981    | 3.945      | 4.166   | 4.296   | 1.612   | 254.555 |
| CPU3    | 14,586,225 | 4.024    | 3.981      | 4.204   | 4.352   | 1.666   | 221.741 |

Table 7. Untraced 60-second tests at 250,000 requested events/s; latency in µs.

| **Configuration** | **Actual events/s** | **Target achieved** | **Outcome** |
|-------------------|---------------------|---------------------|-------------|
| Baseline 1        | 241,426.083         | 96.570%             | FAIL        |
| Baseline 2        | 244,776.367         | 97.911%             | FAIL        |
| Reporter CPU 3    | 243,103.750         | 97.242%             | FAIL        |

All three untraced runs recorded zero queue drops and zero unrecorded results. The optimized maximum (221.741 µs) falls between the baseline maxima; P99 likewise lies between baseline values. Thus, the traced improvement is meaningful evidence for the blocking hypothesis, while the throughput failure remains unresolved.

![Figure 8. DR004: traced maximum latency, untraced maximum latency and target-rate achievement.](figures/06_reporter_affinity.png)

**Figure 8. DR004: traced maximum latency, untraced maximum latency and target-rate achievement.**

The left panel shows the large reduction during tracing. The middle panel shows why the ordinary runs are inconclusive: the optimized maximum lies between the two baselines. All three ordinary runs remain below the 99% target-rate threshold (right panel).

**Decision and measurement:** [DR004 — Reporter CPU affinity](https://github.com/schandraprakash1999-dot/realtime-event-handler/blob/load-testing/decisions/DR004-reporter-affinity-optimization.md) · [Optimization evaluation](https://github.com/schandraprakash1999-dot/realtime-event-handler/blob/load-testing/measurements/07-pi5-optimization-evaluation.md).

## 5 Discussion and conclusion

### 5.1 What the evidence supports

The design processed nominal simulated and GPIO workloads without observed application queue overflow. FIFO had lower typical latency than OTHER in the recorded comparisons, and the Pi had substantially lower measured simulated latency than the VM. The progressive load sweep establishes a tested operating point of 200,000 events/s and a reproducible failing point at 250,000 events/s under the chosen rate criterion. It does not establish a guaranteed worst-case delay, the exact sustainable limit or an equivalent physical GPIO rate.

The near-limit trace revealed a plausible mutex-related delay mechanism rather than a demonstrated cause of the generation-rate shortfall. DR004 substantially improved the traced maximum, but the untraced results remain inconclusive. The improvement is consequently an experimental design candidate, not proof of higher capacity.

### 5.2 Limitations and next steps

First, instrument intended versus actual release timestamps and measure Generator execution/sleep time; this would show whether absolute-timer wakeup, CPU saturation or another mechanism limits requested generation. Second, repeat the same untraced 60-second workload several times for both affinity settings and record CPU utilization, thermal conditions, frequency and event-rate measurements. The observed RT runtime budget (950,000 µs per 1,000,000 µs) is another variable to inspect rather than modify without a separate controlled trial.

Third, make Reporter affinity configurable rather than hardcoding CPU 3; test whether a statistics snapshot design that avoids a shared lock is preferable. Finally, use a repeatable physical stimulus and a logic analyzer to verify electrical GPIO response and edge losses independently. Scheduler-only tracing should be complemented by shorter IRQ-aware targeted capture if feasible.

### 5.3 Peer review

The attached peer project summary concerns Divya Mahadevappa’s two-channel data logger. Appendix C contains a review of its DR4 tick-rate choice, including an independently checked FreeRTOS source. Feedback received on this event-handler project has not been supplied as text; its specific claims, my response and any resulting changes must be added before submission. No response is attributed to the reviewer without that evidence.

### Conclusion

The project demonstrates the value of combining clear task separation, measured performance and trace-led reasoning. It identifies an empirical load failure and implements a justified change, while retaining the distinction between an observed tail-latency improvement and a sustainable throughput improvement.

Appendices A–C are supplied in the companion appendix document: decision records, measurement sheets and the outgoing peer review.

## Appendix — decision records and measurement sheets

The detailed documents below are available in the project's `load-testing` branch. The links open the corresponding files on GitHub (subject to repository permissions and the files being present on that branch).

### Appendix A — Decision records

- [DR001 — Synchronization](https://github.com/schandraprakash1999-dot/realtime-event-handler/blob/load-testing/decisions/DR001-synchronization.md)
- [DR002 — Scheduling](https://github.com/schandraprakash1999-dot/realtime-event-handler/blob/load-testing/decisions/DR002-scheduling.md)
- [DR003 — Handler CPU affinity](https://github.com/schandraprakash1999-dot/realtime-event-handler/blob/load-testing/decisions/DR003-cpu-affinity-optimization.md)
- [DR004 — Reporter CPU affinity](https://github.com/schandraprakash1999-dot/realtime-event-handler/blob/load-testing/decisions/DR004-reporter-affinity-optimization.md)

### Appendix B — Measurement sheets

- [01 — Pi simulated FIFO baseline](https://github.com/schandraprakash1999-dot/realtime-event-handler/blob/load-testing/measurements/01-pi5-fifo-baseline.md)
- [02 — Pi simulated OTHER comparison](https://github.com/schandraprakash1999-dot/realtime-event-handler/blob/load-testing/measurements/02-pi5-other-comparison.md)
- [03 — Pi GPIO FIFO baseline](https://github.com/schandraprakash1999-dot/realtime-event-handler/blob/load-testing/measurements/03-pi5-gpio-fifo-baseline.md)
- [04 — Pi GPIO OTHER comparison](https://github.com/schandraprakash1999-dot/realtime-event-handler/blob/load-testing/measurements/04-pi5-gpio-other-comparison.md)
- [05 — Progressive load testing](https://github.com/schandraprakash1999-dot/realtime-event-handler/blob/load-testing/measurements/05-pi5-load-testing.md)
- [06 — Kernel trace analysis](https://github.com/schandraprakash1999-dot/realtime-event-handler/blob/load-testing/measurements/06-pi5-trace-analysis.md)
- [07 — Reporter optimization evaluation](https://github.com/schandraprakash1999-dot/realtime-event-handler/blob/load-testing/measurements/07-pi5-optimization-evaluation.md)

Additional evidence: [measurement data](https://github.com/schandraprakash1999-dot/realtime-event-handler/tree/load-testing/measurements/data) and [trace directory](https://github.com/schandraprakash1999-dot/realtime-event-handler/tree/load-testing/measurements/traces). Large raw files may be stored separately.

## References

[^1]: Sebastian Andrzej Siewior, “[Theory of operation](https://docs.kernel.org/6.18/core-api/real-time/theory.html),” Linux Kernel 6.18 documentation, Preface and Priority inheritance, accessed 16 December 2026.

[^2]: Linux man-pages project, “[sched(7)](https://www.man7.org/linux/man-pages/man7/sched.7.html),” SCHED_FIFO and SCHED_OTHER, accessed 16 December 2026.

[^3]: Linux man-pages project, “[sem_overview(7)](https://www.man7.org/linux/man-pages/man7/sem_overview.7.html),” Description, accessed 16 December 2026.

[^4]: libgpiod documentation, “[GPIO line definitions](https://libgpiod.readthedocs.io/en/master/core_line_defs.html),” edge, bias and clock enums, accessed 16 December 2026.
