# Measurement 3: Raspberry Pi 5 GPIO SCHED_OTHER Baseline

## Hypothesis

H1: With the Raspberry Pi 5 running a PREEMPT_RT kernel, the SCHED_OTHER scheduling policy may produce higher reaction latency and more variation than SCHED_FIFO. The application uses a physical GPIO button as the event source and a GPIO LED as the output. System activity and scheduling delays may produce latency outliers.

This is a hypothesis to be evaluated against the measurements; one run is not sufficient to establish a general result.

## Independent/dependent variables

- Independent condition: application threads use SCHED_OTHER.
- Dependent variables: mean, median, p95, p99 and maximum reaction latency; handled GPIO events; generator queue drops; detection-to-handler queue drops.

## Procedure

- Run duration: 60 seconds.
- Seed: 123456789.
- Verify PREEMPT_RT and application thread scheduling configuration.
- Record Raspberry Pi hardware and software configuration.
- Connect the physical button to GPIO17 and the LED to GPIO27.
- Save raw GPIO results and snapshots.
- Calculate latency statistics from the recorded CSV file.

## Results (Raspberry Pi 5 GPIO SCHED_OTHER Baseline)

- **Hardware:** Raspberry Pi 5.
- **Operating system:** Raspberry Pi OS / Debian GNU/Linux 13 (Trixie).
- **Kernel / PREEMPT_RT:** `6.18.65+rpt-rpi-v8-rt`.
- **CPU cores:** 4.
- **RAM:** Not recorded.
- **Compiler version:** GCC 14.2.0-19 (Debian 14.2.0-19).
- **GPIO library:** libgpiod 2.2.1.
- **Mode:** Physical GPIO event handling.
- **GPIO chip:** `/dev/gpiochip0`.
- **GPIO input:** GPIO17 (push button, pull-up, falling edge).
- **GPIO output:** GPIO27 (LED).
- **Exact command:**
  ```bash
  sudo ./event_handler --mode gpio --duration 60 --seed 123456789 --policy other \
    --cpu-generator 1 --cpu-processing 0 \
    --gpio-chip /dev/gpiochip0 \
    --gpio-input 17 --gpio-output 27
  ```
- **Actual policies/priorities verified:** SCHED_OTHER was selected for the application run. Independent verification of all thread scheduling settings: Not recorded.
- **Handled GPIO events:** 74
- **Generator drops:** 0
- **Detection/handler queue drops:** 0
- **Mean latency:** 27.952 µs
- **Median latency:** 27.000 µs
- **p95 latency:** 35.619 µs
- **p99 latency:** 60.722 µs
- **Minimum latency:** 15.685 µs
- **Maximum latency:** 61.574 µs
- **Raw results file:** `measurements/data/pi-gpio-other-results.csv`

- **Interpretation:** The Raspberry Pi 5 GPIO SCHED_OTHER experiment handled 74 physical button events during the 60-second run without generator or handler queue drops. Mean reaction latency was 27.952 µs, and 99% of measured reactions completed within approximately 60.722 µs. These values describe the observed run only. The number of handled events depends on the number of manual button presses and should not be interpreted as a controlled throughput measurement.

- **Deviations / anomalies:** The experiment used a physical GPIO button connected to GPIO17 and an LED connected to GPIO27. Button presses were manual and were not generated at fixed intervals. The GPIO event timestamp was provided by libgpiod using CLOCK_MONOTONIC. Latency was measured in software from the GPIO event timestamp to the timestamp after the GPIO output operation. No oscilloscope or logic analyzer was used, so this is not a direct electrical pin-to-pin measurement. RAM and independent verification of all thread scheduling settings were not recorded. The GPIO event uses a fixed `sensor_value` of 1.0 because the button is a digital input, not an analog sensor.

## Conclusion

The Raspberry Pi 5 GPIO experiment using SCHED_OTHER completed with 74 handled events and zero reported queue drops. The measured mean reaction latency was 27.952 µs, with a P99 of 60.722 µs.

This measurement provides the physical GPIO SCHED_OTHER baseline for comparison with the GPIO SCHED_FIFO experiment. Further repeated runs with a controlled input-event source would provide a stronger comparison.
