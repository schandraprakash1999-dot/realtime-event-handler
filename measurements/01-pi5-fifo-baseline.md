# Measurement 1: Raspberry Pi 5 FIFO baseline

## Hypothesis

H1: With the Raspberry Pi 5 running a PREEMPT_RT kernel and the chosen fixed priorities, the FIFO baseline will process the generated event stream with no queue overflow under the nominal 1–10 ms event interval. Detection's high priority should keep event-to-handler reaction latency relatively low, although hardware activity and system interference may produce outliers.

## Independent/dependent variables

- Independent condition: all application threads use SCHED_FIFO.
- Dependent variables: mean, median, p95, p99 and maximum reaction latency; handled events; generator queue drops; detection-to-handler queue drops.

## Procedure

- Run duration: 60 seconds.
- Seed: 123456789.
- Verify PREEMPT_RT and all thread policies/priorities.
- Record Raspberry Pi hardware and software configuration.
- Save raw `results.csv` and `snapshots.csv`.

## Results (Raspberry Pi 5 SCHED_FIFO Baseline)

- **Hypothesis commit hash:** Not recorded for this Raspberry Pi measurement.
- **Run date/time:** Exact experiment start time not recorded.
- **Hardware:** Raspberry Pi 5.
- **Operating system:** Raspberry Pi OS / Debian GNU/Linux 13 (Trixie).
- **Kernel / PREEMPT_RT:** `6.18.65+rpt-rpi-v8-rt`.
- **CPU cores:** 4.
- **RAM:** Not recorded.
- **Compiler version:** GCC 14.2.0-19 (Debian 14.2.0-19).
- **Mode:** Simulated event generation.
- **Exact command:** The recorded run used a 60-second SCHED_FIFO experiment with generator CPU 1 and processing CPU 0. Confirm the original terminal history before treating this reconstructed command as exact:
  ```bash
  sudo ./event_handler --mode simulated --duration 60 --policy fifo --cpu-generator 1 --cpu-processing 0
  ```
- **Actual policies/priorities verified:** Intended configuration:
  - Main: SCHED_FIFO, priority 1.
  - Reporter: SCHED_FIFO, priority 10.
  - Handler: SCHED_FIFO, priority 60.
  - Detection: SCHED_FIFO, priority 80.
  - Generator: SCHED_FIFO, priority 70.
  - Independent verification of all five Raspberry Pi thread priorities: Not recorded.
- **Handled:** 10,859
- **Generator drops:** 0
- **Detection drops:** 0
- **Mean latency:** 6.846 µs
- **Median latency:** 6.889 µs
- **p95 latency:** 7.370 µs
- **p99 latency:** 11.315 µs
- **Minimum latency:** 5.648 µs
- **Maximum latency:** 34.075 µs
- **Difference from SCHED_OTHER:** SCHED_FIFO had 1.942 µs lower mean latency (22.1%), 1.889 µs lower median latency (21.5%), 2.223 µs lower p95 latency (23.2%), 2.574 µs lower p99 latency (18.5%), and 44.055 µs lower maximum latency (56.4%). It also handled 105 more events. Both runs recorded zero queue drops.

- **Interpretation:** The Raspberry Pi 5 SCHED_FIFO baseline processed 10,859 events in approximately 60 seconds without generator or detection queue drops. Mean reaction latency was 6.846 µs, and 99% of measured reactions completed within approximately 11.315 µs. The measurements support the hypothesis that fixed-priority scheduling provides responsive event processing in this test environment. Compared with the Raspberry Pi SCHED_OTHER run, FIFO achieved lower latency across the reported metrics. These results represent one run per scheduling policy and do not establish guaranteed worst-case latency.

- **Deviations / anomalies:** The experiment used simulated events, a random seed of 123456789, generator CPU 1 and processing CPU 0. No queue drops were observed. Exact experiment start time, RAM and independent verification of all five thread priorities were not recorded. This was a Raspberry Pi 5 hardware test using simulated events, not a physical GPIO button-to-LED measurement.
