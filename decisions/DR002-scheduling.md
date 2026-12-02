# DR-002: Fixed-priority SCHED_FIFO scheduling

- Status: Accepted
- Date: 2026-12-01
- Context: The system should react quickly to events and demonstrate
  fixed-priority real-time scheduling on a PREEMPT_RT Linux VM.
- Decision: Use SCHED_FIFO for all application threads in the baseline, with
  detection 80, generator 70, handler 60, reporter 10, and main 1. Pin the
  generator and reporter to virtual CPU 1, and detection and handler to
  virtual CPU 0.
- Rationale: Detection has the highest worker priority because its work is
  intentionally short. The handler is next because it performs the deferred
  event reaction. The generator must run often enough to create input, and
  the reporter is deliberately low priority. CPU affinity reduces direct
  competition between event generation and event processing.
- Consequences: SCHED_FIFO requires privileges and can starve lower-priority
  work if a thread fails to block or yield. The generator sleeps after each
  event, and all worker threads block on semaphores or sleep when idle.
  Affinity and guest priorities do not prevent host-level VM pauses.
- Alternatives considered: SCHED_OTHER (fair scheduling rather than fixed
  real-time priorities); placing every thread on one CPU (more contention).
- Validation:
  - Verified all five application threads using `chrt -p`.
  - Confirmed the baseline threads used SCHED_FIFO with their intended priorities.
  - Executed a 60-second SCHED_FIFO baseline experiment and a 60-second SCHED_OTHER comparison experiment.
  - SCHED_FIFO achieved a mean reaction latency of 266.226 µs, compared with 312.804 µs for SCHED_OTHER.
  - SCHED_FIFO achieved a p99 latency of 658.307 µs, compared with 927.895 µs for SCHED_OTHER.
  - Both experiments recorded zero generator queue drops and zero detection/handler queue drops.
  - The results support the decision to use fixed-priority SCHED_FIFO scheduling for the baseline configurati    on.
