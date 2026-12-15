# Measurement 3: Raspberry Pi 5 GPIO SCHED_FIFO Baseline

## Hypothesis

H1: With the Raspberry Pi 5 running a PREEMPT_RT kernel and the chosen fixed priorities, the GPIO SCHED_FIFO baseline will process physical button events without queue overflow. Detection's high priority should keep GPIO event-to-handler reaction latency relatively low, although hardware activity and system interference may produce outliers.

## Independent/dependent variables

- Independent condition: application threads use SCHED_FIFO.
- Dependent variables: mean, median, p95, p99 and maximum reaction latency; handled GPIO events; generator queue drops; detection-to-handler queue drops.

## Procedure

- Run duration: 60 seconds.
- Seed: 123456789.
- Verify PREEMPT_RT and application thread scheduling configuration.
- Connect the physical button to GPIO17 and the LED to GPIO27.
- Record Raspberry Pi hardware and software configuration.
- Save raw GPIO `results.csv` and `snapshots.csv`.

## Results (Raspberry Pi 5 GPIO SCHED_FIFO Baseline)

- **Hardware:** Raspberry Pi 5.
- **Operating system:** Raspberry Pi OS / Debian GNU/Linux 13 (Trixie).
- **Kernel / PREEMPT_RT:** `6.18.65+rpt-rpi-v8-rt`.
- **CPU cores:** 4.
- **RAM:** Not recorded.
- **Compiler version:** GCC 14.2.0-19 (Debian 14.2.0-19).
- **GPIO library:** libgpiod 2.2.1.
- **Mode:** Physical GPIO event handling.
- **GPIO chip:** `/dev/gpiochip0`.
- **GPIO input:** GPIO17 (button, pull-up, falling edge).
- **GPIO output:** GPIO27 (LED).
- **Exact command:**
  ```bash
  sudo ./event_handler --mode gpio --duration 60 --seed 123456789 --policy fifo \
    --cpu-generator 1 --cpu-processing 0 \
    --gpio-chip /dev/gpiochip0 \
    --gpio-input 17 --gpio-output 27
  ```
- **Actual policies/priorities verified:** Intended configuration:
  - Main: SCHED_FIFO, priority 1.
  - Reporter: SCHED_FIFO, priority 10.
  - Handler: SCHED_FIFO, priority 60.
  - Detection: SCHED_FIFO, priority 80.
  - Generator: SCHED_FIFO, priority 70.
  - Independent verification of all five Raspberry Pi thread priorities: Not recorded.
- **Handled GPIO events:** 126
- **Generator drops:** 0
- **Detection/handler queue drops:** 0
- **Mean latency:** 22.570 µs
- **Median latency:** 23.064 µs
- **p95 latency:** 31.537 µs
- **p99 latency:** 47.769 µs
- **Minimum latency:** 9.130 µs
- **Maximum latency:** 64.444 µs
- **Raw results file:** `measurements/data/pi-gpio-fifo-results.csv`
- **Difference from GPIO SCHED_OTHER:** SCHED_FIFO had 5.382 µs lower mean latency (19.3%), 3.936 µs lower median latency (14.6%), 4.082 µs lower p95 latency (11.5%), and 12.953 µs lower p99 latency (21.3%). However, its maximum latency was 2.870 µs higher. Both runs recorded zero queue drops. The number of handled events differed because button presses were manual and not controlled.

- **Interpretation:** The Raspberry Pi 5 GPIO SCHED_FIFO experiment handled 126 physical button events during the 60-second run without generator or detection/handler queue drops. Mean reaction latency was 22.570 µs, and 99% of measured reactions completed within approximately 47.769 µs. Compared with the GPIO SCHED_OTHER run, FIFO achieved lower mean, median, p95 and p99 latency, but a slightly higher maximum latency. These measurements support the hypothesis that fixed-priority scheduling provides responsive GPIO event processing in this test environment. They represent one run per scheduling policy and do not establish guaranteed worst-case latency.

- **Deviations / anomalies:** The experiment used a physical GPIO button connected to GPIO17 and an LED connected to GPIO27. Button presses were manual rather than generated at fixed intervals. The GPIO event timestamp was provided by libgpiod using `CLOCK_MONOTONIC`, and reaction latency was calculated using a software timestamp taken after the GPIO output operation. No oscilloscope or logic analyzer was used for the latency calculation. The GPIO event uses a fixed `sensor_value` of 1.0 because the button is a digital input, not an analog sensor. Exact experiment start time, RAM and independent verification of all five thread priorities were not recorded. This was a Raspberry Pi 5 hardware test using physical GPIO events, not simulated event generation.

## Conclusion

The Raspberry Pi 5 GPIO SCHED_FIFO experiment completed with 126 handled events and zero reported queue drops. The measured mean reaction latency was 22.570 µs, with a P99 of 47.769 µs.

Compared with the GPIO SCHED_OTHER experiment, FIFO achieved lower latency across the mean, median, P95 and P99 metrics. However, the maximum latency was slightly higher. Repeated experiments with a controlled input-event source would provide a stronger comparison.
