# Real-Time Event Handler — CPU Affinity Optimization

This branch evaluates CPU-affinity improvements to a C11/POSIX-thread real-time event handler on a Raspberry Pi 5 running PREEMPT_RT Linux. The aim is to reduce scheduling interference and reaction latency while preserving the original deferred-processing architecture.

## 1. Experimental platform

| Property | Configuration |
|---|---|
| Hardware | Raspberry Pi 5, four CPU cores |
| Operating system | Raspberry Pi OS / Debian 13 |
| Kernel | 6.18.65+rpt-rpi-v8-rt |
| Scheduling | SCHED_FIFO |
| GPIO library | libgpiod 2.2.1 |
| GPIO input / output | GPIO17 (button) / GPIO27 (LED) |
| Trace tools | trace-cmd, KernelShark |
| Random seed | 123456789 |

## 2. Architecture and CPU assignments

```text
Generator --> SPSC queue --> Detection --> SPSC queue --> Handler
                                                            |
                                                     Shared statistics
                                                            |
                                                         Reporter
```

Counting semaphores signal pending events. The Handler and Reporter share a statistics mutex configured to request priority inheritance. Scheduling priorities remain unchanged throughout the two affinity experiments.

| Thread | FIFO priority | Baseline CPU | DR003 GPIO CPU | DR004 load-test CPU |
|---|---:|---:|---:|---:|
| Generator | 70 | 1 | 1 | 1 |
| Detection | 80 | 0 | 0 | 0 |
| Handler | 60 | 0 | 2 | 0 |
| Reporter | 10 | 1 | 1 | 3 |

**DR003 and DR004 were evaluated separately.** The DR004 load test keeps Handler on CPU 0; it is not a combined Handler/Reporter optimization. CPU affinity does not reserve a CPU exclusively or eliminate interrupt activity.

## 3. Build

On the Raspberry Pi 5:

```bash
sudo apt install build-essential pkg-config libgpiod-dev gpiod python3 trace-cmd
cd ~/realtime-event-handler
make clean
make
./event_handler --help
```

Save existing results.csv and snapshots.csv before rebuilding or starting another run.

## 4. DR003 — Move Handler to CPU 2 (GPIO)

The original Detection and Handler threads share CPU 0. Detection has priority 80, while Handler has priority 60. Consequently, a runnable Handler can wait for Detection to finish or block. Moving Handler to CPU 2 allows both threads to run independently when their work permits.

### Code change

In `src/main.c`, the configurable Handler CPU is passed to the thread-start function:

```c
thread_start(handler_thread, 60, config.cpu_handler,
             &handler, "handler")
```

Set `--cpu-handler 0` for baseline or `--cpu-handler 2` for optimization. For this comparison, Reporter must remain on CPU 1. Restore its original affinity argument `config.cpu_generator` if using the later DR004 code.

### Run GPIO baseline

```bash
sudo ./event_handler --mode gpio --duration 60 --seed 123456789 \
  --policy fifo --cpu-generator 1 --cpu-processing 0 --cpu-handler 0 \
  --gpio-chip /dev/gpiochip0 --gpio-input 17 --gpio-output 27
```

Save the output under distinct filenames before the next experiment.

### Run GPIO optimization

```bash
sudo ./event_handler --mode gpio --duration 60 --seed 123456789 \
  --policy fifo --cpu-generator 1 --cpu-processing 0 --cpu-handler 2 \
  --gpio-chip /dev/gpiochip0 --gpio-input 17 --gpio-output 27
```

Press the button during each run. The Handler toggles the LED. The latency is measured from the kernel GPIO edge timestamp to the userspace timestamp after the GPIO output operation.

### GPIO results

| Metric | Baseline | Handler CPU 2 |
|---|---:|---:|
| Recorded events | 126 | 432 |
| Mean (µs) | 22.570 | 19.757 |
| Median (µs) | 23.064 | 19.074 |
| P95 (µs) | 31.537 | 28.283 |
| P99 (µs) | 47.769 | 42.598 |
| Minimum (µs) | 9.130 | 9.833 |
| Maximum (µs) | 64.444 | 46.537 |

Mean GPIO latency decreased by **12.46%**, and maximum observed latency decreased by **27.79%**.

The scheduler trace also showed a reduction in Handler wakeup-to-execution delay:

| Trace metric | Baseline (CPU 0) | Optimized (CPU 2) |
|---|---:|---:|
| Matched wakeups | 14 | 262 |
| Mean (µs) | 3.929 | 2.183 |
| Median (µs) | 4.000 | 2.000 |
| P95 (µs) | 5.350 | 3.000 |
| P99 (µs) | 5.870 | 4.000 |
| Maximum (µs) | 6.000 | 4.000 |

The mean scheduling delay decreased by approximately 44.44%. Manual button presses and unequal sample counts limit the comparison; this is preliminary evidence, not a guaranteed worst-case improvement.

## 5. DR004 — Move Reporter to CPU 3 (load testing)

### Motivation

The baseline sustained 200,000 simulated events/s in a 60-second run. At the requested rate of 250,000 events/s (4 µs interval), two baseline experiments achieved only 96.570% and 97.911% of the target, failing the study's 99% target-rate criterion despite zero application queue drops.

The scheduler trace near this limit recorded a 521.556 µs reaction-latency outlier for event 169411. Handler slept for approximately 477 µs, while Reporter showed an inherited priority equivalent to Handler's priority. The higher-priority Generator shared Reporter's CPU 1, and Reporter later woke Handler.

This pattern supports the explanation that the Handler was blocked on the shared statistics mutex while Reporter was delayed. Priority inheritance could not give Reporter a priority higher than Generator. Because the Handler records the reaction timestamp before updating statistics, this blocking can delay subsequent events. The scheduler trace does not identify the precise lock address or prove the cause of the untraced throughput shortfall.

### Code change in src/main.c

Before:

```c
thread_start(reporter_thread, 10, config.cpu_generator,
             &reporter, "reporter")
```

After:

```c
thread_start(reporter_thread, 10, 3,
             &reporter, "reporter")
```

Keep the surrounding thread-start condition and error handling unchanged. The Reporter CPU is hardcoded in this experimental implementation; no `--cpu-reporter` option is assumed. The change requires an available CPU 3, so restore the baseline argument when using a two-core VM.

### Reproduce baseline and optimized load tests

Build once with Reporter on CPU 1, run the command below and save the outputs. Change only the Reporter affinity to CPU 3, rebuild and repeat the same command:

```bash
sudo ./event_handler --mode simulated --duration 60 --seed 123456789 \
  --policy fifo --cpu-generator 1 --cpu-processing 0 --cpu-handler 0 \
  --interval-us 4
```

Absolute-time fixed-interval generation requests 250,000 events/s. The application reports achieved rate, handled events, queue drops and unrecorded results.

### Untraced performance (60 seconds)

| Metric | Baseline 1 | Baseline 2 | Reporter CPU 3 |
|---|---:|---:|---:|
| Handled events | 14,485,565 | 14,686,582 | 14,586,225 |
| Actual events/s | 241,426.083 | 244,776.367 | 243,103.750 |
| Target achieved | 96.570% | 97.911% | 97.242% |
| Mean (µs) | 4.032 | 3.981 | 4.024 |
| Median (µs) | 3.888 | 3.945 | 3.981 |
| P95 (µs) | 4.760 | 4.166 | 4.204 |
| P99 (µs) | 6.371 | 4.296 | 4.352 |
| Maximum (µs) | 139.740 | 254.555 | 221.741 |
| Queue drops | 0 | 0 | 0 |
| Unrecorded results | 0 | 0 | 0 |
| Meets 99% rate criterion | No | No | No |

Reporter affinity separates Reporter from Generator, but the untraced results do not demonstrate a consistent performance improvement or resolve the generation-rate limitation.

### Traced performance (short scheduler-only runs)

| Metric | Baseline | Reporter CPU 3 |
|---|---:|---:|
| Recorded events | 343,841 | 384,343 |
| Mean (µs) | 5.509 | 5.347 |
| Median (µs) | 5.352 | 5.222 |
| P95 (µs) | 6.704 | 5.926 |
| P99 (µs) | 9.889 | 8.889 |
| Maximum (µs) | 521.556 | 57.740 |

The maximum observed traced latency decreased by **88.93%**. Reporter execution on CPU 3 was confirmed in the optimized trace. Trace recording changes system timing, so these results must not be directly compared with the untraced 60-second experiments.

## 6. Verify thread affinity and analyze results

While the application is running, use a second terminal:

```bash
ps -T -p "$(pgrep -n -x event_handler)" -o pid,tid,cls,rtprio,psr,comm
```

PSR shows the last observed CPU; to check the allowed affinity mask of an individual thread, use `taskset -pc TID`, replacing TID with the thread ID.

Compare GPIO CSV measurements (when the raw files are available locally):

```bash
python3 calculate_latency.py \
  measurements/data/pi-gpio-fifo-results.csv \
  measurements/data/pi-gpio-optimized-results.csv
```

Compare load-test CSV measurements:

```bash
python3 calculate_latency.py \
  measurements/data/load-testing/baseline/250000eps-results.csv \
  measurements/data/load-testing/baseline/250000eps-repeat-results.csv \
  measurements/data/load-testing/optimized/250000eps-results.csv
```

## 7. Record a scheduler trace

Use the relevant Reporter configuration and rebuild before each recording. Choose a new output filename for each trace.

```bash
mkdir -p measurements/traces/load-testing

sudo trace-cmd record \
  -o measurements/traces/load-testing/reproduction-optimized.dat \
  -C mono -b 131072 \
  -e sched:sched_switch -e sched:sched_wakeup \
  -- ./event_handler --mode simulated --duration 2 --seed 123456789 \
  --policy fifo --cpu-generator 1 --cpu-processing 0 --cpu-handler 0 \
  --interval-us 4
```

The buffer setting requests 128 MiB per CPU; ensure enough RAM is available. The initial broader trace lost millions of trace records, so use short scheduler-only recordings for this comparison and check for losses:

```bash
sudo trace-cmd report \
  -i measurements/traces/load-testing/reproduction-optimized.dat \
  > measurements/traces/load-testing/reproduction-optimized.txt

grep -iE 'lost|missed' \
  measurements/traces/load-testing/reproduction-optimized.txt | head
```

Save the matching CSV files before another run. Open the DAT file in KernelShark on a graphical Linux desktop to inspect the Generator, Detection, Handler and Reporter timelines. This scheduler-only recording cannot independently establish interrupt timings.

## 8. Related documentation

- [DR003 — CPU affinity optimization](decisions/DR003-cpu-affinity-optimization.md)
- [DR004 — Reporter affinity optimization](decisions/DR004-reporter-affinity-optimization.md)
- [Load testing](measurements/05-pi5-load-testing.md)
- [Trace analysis](measurements/06-pi5-trace-analysis.md)
- [Optimization evaluation](measurements/07-pi5-optimization-evaluation.md)

If DR004 has no Markdown extension in the repository, rename it to match the link above. Large raw CSVs and trace recordings may be kept in the separate measurement archive; the commands that analyze those files require them to be present locally.

## 9. Conclusion

The experiments preserve the original thread model, synchronization primitives and FIFO priorities. DR003 reduces observed GPIO reaction latency and Handler scheduling delay. DR004 addresses a trace-supported mutex-blocking mechanism and substantially reduces the observed traced latency spike. However, the untraced 250,000-events/s test still fails the chosen throughput criterion. Further controlled repetitions and investigation of Generator release timing are needed before claiming a higher sustainable event rate.
