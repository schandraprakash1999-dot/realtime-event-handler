# Measurement 2: Raspberry Pi 5 SCHED_OTHER comparison

## Hypothesis

H2: Under the same event workload and CPU affinity, SCHED_OTHER will have higher tail reaction latency (p99 and/or maximum) than the SCHED_FIFO baseline because it does not provide the application's fixed-priority preemption order. The size of the difference may be affected by hardware activity and background system load.

## Independent/dependent variables

- Independent condition: scheduling policy changes from SCHED_FIFO to SCHED_OTHER for all application threads.
- Dependent variables: mean, median, p95, p99 and maximum reaction latency; handled events; generator queue drops; detection-to-handler queue drops.

## Controlled variables

Keep duration, seed, CPU affinity, queue capacity, Raspberry Pi hardware, kernel, binary and event-generation algorithm the same as the baseline. Record any unavoidable differences.

## Procedure

- Run duration: 60 seconds.
- Use the same seed as the FIFO baseline.
- Verify SCHED_OTHER with `chrt -p`; do not assume the requested policy worked.
- Save raw CSV files under comparison-specific names.

## Results (Raspberry Pi 5 SCHED_OTHER Comparison)

- **Hypothesis commit hash:** Not recorded for this Raspberry Pi measurement.
- **Run date/time:** Exact experiment start time not recorded.
- **Hardware:** Raspberry Pi 5.
- **Operating system:** Raspberry Pi OS / Debian GNU/Linux 13 (Trixie).
- **Kernel / PREEMPT_RT:** `6.18.65+rpt-rpi-v8-rt`.
- **CPU cores:** 4.
- **RAM:** Not recorded.
- **Compiler version:** GCC 14.2.0-19 (Debian 14.2.0-19).
- **Mode:** Simulated event generation.
- **Exact command:** The recorded run used a 60-second SCHED_OTHER experiment with generator CPU 1 and processing CPU 0. Confirm the original terminal history before treating this reconstructed command as exact:
  ```bash
  sudo ./event_handler --mode simulated --duration 60 --policy other --cpu-generator 1 --cpu-processing 0
  ```
- **Actual policies verified:** SCHED_OTHER was selected for the comparison run. Independent verification of all five thread policies with `chrt -p`: Not recorded.
- **Handled:** 10,754
- **Generator drops:** 0
- **Detection drops:** 0
- **Mean latency:** 8.788 µs
- **Median latency:** 8.778 µs
- **p95 latency:** 9.593 µs
- **p99 latency:** 13.889 µs
- **Minimum latency:** 6.796 µs
- **Maximum latency:** 78.130 µs

- **Difference from SCHED_FIFO:**
  - Mean latency: 1.942 µs higher (+22.1%).
  - Median latency: 1.889 µs higher (+21.5%).
  - p95 latency: 2.223 µs higher (+23.2%).
  - p99 latency: 2.574 µs higher (+18.5%).
  - Maximum latency: 44.055 µs higher (+56.4%).
  - Handled 105 fewer events than SCHED_FIFO.
  - Both runs recorded zero queue drops.

- **Interpretation:** The Raspberry Pi 5 SCHED_OTHER comparison run processed 10,754 simulated events in approximately 60 seconds without generator or detection queue drops. Its mean reaction latency was 8.788 µs, and its 99th-percentile latency was 13.889 µs. Compared with SCHED_FIFO, SCHED_OTHER had higher latency across all reported latency metrics. These results support the hypothesis that fixed-priority SCHED_FIFO scheduling provides better event-processing responsiveness in this test environment. However, only one run per policy was performed, so repeated experiments would be needed to confirm consistency. The measurements do not establish guaranteed worst-case latency.

- **Deviations / anomalies:** The experiment used simulated events on Raspberry Pi 5, with generator CPU 1 and processing CPU 0. No queue drops were observed. Exact experiment start time, RAM and independent verification of all five thread policies were not recorded. This was not a physical GPIO button-to-output measurement.
