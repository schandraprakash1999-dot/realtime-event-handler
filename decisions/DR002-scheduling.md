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
- Validation: Inspect every thread with `chrt -p` while the program runs.
  Compare FIFO with SCHED_OTHER using the same workload and configuration.
