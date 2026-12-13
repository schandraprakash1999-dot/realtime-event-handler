# Measurement 3: Raspberry Pi 5 GPIO SCHED_OTHER comparison

## Hypothesis

H2: Under the same GPIO event source, hardware, kernel and CPU affinity, SCHED_OTHER will have higher tail reaction latency (p99 and/or maximum) than the SCHED_FIFO GPIO baseline because it does not provide the application's fixed-priority preemption order. The size of the difference may be affected by hardware activity, background system load and the timing of manual button presses.

## Independent/dependent variables

- Independent condition: scheduling policy changes from SCHED_FIFO to SCHED_OTHER for the application threads.
- Dependent variables: mean, median, p95, p99 and maximum reaction latency; handled GPIO events; generator queue drops; detection-to-handler queue drops.

## Controlled variables

Keep duration, seed, CPU affinity, queue capacity, Raspberry Pi hardware, kernel, binary, GPIO chip, input/output lines and event-handling algorithm the same as the FIFO baseline. Record any unavoidable differences. Button presses were manual, so the number and timing of events were not controlled.

## Procedure

- Run duration: 60 seconds.
- Use the same seed as the FIFO GPIO baseline.
- Use the same GPIO input (GPIO17) and output (GPIO27).
- Verify SCHED_OTHER with `chrt -p`; do not assume the requested policy worked.
- Save the raw CSV file under a comparison-specific name.

## Results (Raspberry Pi 5 GPIO SCHED_OTHER Comparison)

- **Hypothesis commit hash:** Not recorded for this Raspberry Pi GPIO measurement.
- **Run date/time:** Exact experiment start time not recorded.
- **Hardware:** Raspberry Pi 5.
- **Operating system:** Raspberry Pi OS / Debian GNU/Linux 13 (Trixie).
- **Kernel / PREEMPT_RT:** `6.18.65+rpt-rpi-v8-rt`.
- **CPU cores:** 4.
- **RAM:** Not recorded.
- **Compiler version:** GCC 14.2.0-19 (Debian 14.2.0-19).
- **Mode:** Physical GPIO button input and LED output.
- **GPIO chip:** `/dev/gpiochip0`.
- **GPIO input:** GPIO17 (button, pull-up, falling edge).
- **GPIO output:** GPIO27 (LED).
- **Exact command:**
  ```bash
  sudo ./event_handler --mode gpio --duration 60 --seed 123456789 --policy other \\
    --cpu-generator 1 --cpu-processing 0 \\
    --gpio-chip /dev/gpiochip0 \\
    --gpio-input 17 --gpio-output 27
  ```
- **Actual policies verified:** SCHED_OTHER was selected for the comparison run. Independent verification of all application thread policies with `chrt -p`: Not recorded.
- **Handled:** 74
- **Generator drops:** 0
- **Detection-to-handler queue drops:** 0
- **Mean latency:** 27.952 µs
- **Median latency:** 27.000 µs
- **p95 latency:** 35.619 µs
- **p99 latency:** 60.722 µs
- **Minimum latency:** 15.685 µs
- **Maximum latency:** 61.574 µs

- **Difference from SCHED_FIFO GPIO baseline:**
  - Mean latency: 5.382 µs higher (+23.8%).
  - Median latency: 3.936 µs higher (+17.1%).
  - p95 latency: 4.082 µs higher (+13.0%).
  - p99 latency: 12.953 µs higher (+27.1%).
  - Maximum latency: 2.870 µs lower (-4.5%).
  - Handled 52 fewer events than SCHED_FIFO (74 compared with 126).
  - Both runs recorded zero queue drops.

- **Interpretation:** The Raspberry Pi 5 GPIO SCHED_OTHER comparison run handled 74 physical button events in 60 seconds without generator or detection-to-handler queue drops. Its mean reaction latency was 27.952 µs, and its 99th-percentile latency was 60.722 µs. Compared with the SCHED_FIFO GPIO baseline, SCHED_OTHER had higher mean, median, p95 and p99 latency. Its maximum observed latency was 2.870 µs lower than the FIFO run, so the maximum did not follow the hypothesis. These results partly support the hypothesis for this pair of runs, but do not show that FIFO is better for every latency metric. Only one run per policy was performed, and button presses were manual; therefore, the event counts are not a controlled throughput comparison. Repeated runs with a controlled input-event source would be needed to assess consistency. The measurements do not establish guaranteed worst-case latency.

- **Measurement meaning:** The latency is measured in userspace from the GPIO edge-event timestamp supplied by libgpiod to the software timestamp taken after the GPIO output operation. It is not a direct electrical measurement from the GPIO17 input edge to the GPIO27 output edge. A logic analyzer or oscilloscope would be required for a pin-to-pin measurement. The GPIO input is digital, so the event path uses a fixed `sensor_value` of `1.0`; it is not an analog sensor reading.

- **Deviations / anomalies:** The experiment used a physical GPIO button on GPIO17 and an LED on GPIO27, with generator CPU 1 and processing CPU 0. No queue drops were observed. Exact experiment start time, RAM and independent verification of all application thread policies were not recorded. Button presses were manual and not controlled to occur at fixed intervals. The maximum latency was slightly lower for SCHED_OTHER than for SCHED_FIFO, despite higher p99 latency.

