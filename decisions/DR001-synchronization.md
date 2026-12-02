# DR-001: Counting semaphores, SPSC queues, and statistics mutex

- Status: Accepted
- Date: 2026-12-01
- Context: Events can arrive every 1–10 ms while the handler is still busy.
  Each event's timestamp must be retained, and the reporter must read a
  consistent statistics snapshot.
- Decision:
  1. Use a counting semaphore for each producer-to-consumer notification.
  2. Store event records in fixed-capacity SPSC ring buffers.
  3. Protect shared statistics with a POSIX mutex configured for
     `PTHREAD_PRIO_INHERIT` where supported.
  4. Keep mutex use out of the detection thread.
- Rationale: A binary semaphore may coalesce multiple pending notifications.
  A counting semaphore preserves the number of notifications, while the
  queue stores the timestamp and sensor value. The mutex makes the handler's
  statistics update atomic with respect to the reporter's snapshot.
  The semaphore does not contain the event data itself. It only informs the consumer that an event is availab  le. The corresponding event record, including its timestamp and sensor value, is stored in the ring buffer.  This separation ensures that multiple pending events can be processed individually without losing their ass  ociated timestamps, provided the queue does not overflow.
- Consequences: Queue capacity is finite, so overflow must be counted.
  The SPSC queue is valid only while each queue has exactly one producer and
  one consumer. Priority inheritance can reduce unbounded priority inversion
  caused by a lower-priority mutex owner, but it does not eliminate all
  scheduling delays.
- Alternatives considered: A binary semaphore (can coalesce pending events);
  a mutex in detection (unnecessary and unsafe as an ISR analogue); a
  dynamically allocated linked queue (allocation is not appropriate in
  time-critical threads).
- Validation: Compare queue drop counts and event latency under the baseline
  and comparison workloads. Confirm that detection never locks the
  statistics mutex.
