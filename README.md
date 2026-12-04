# Deferred event handling with POSIX threads

A teaching implementation of a simulated real-time event-handling pipeline.
The program uses four POSIX threads, two SPSC ring buffers, counting
semaphores, and a priority-inheritance mutex for shared statistics.

## 1. Architecture

1. **Generator** creates simulated sensor events every 1–10 ms. Each event
   receives a `CLOCK_MONOTONIC` timestamp and a simulated sensor value
   (sine wave plus deterministic noise).
2. **Detection** waits on a counting semaphore, removes one event from the
   generator queue, puts it into the handler queue, and signals the handler.
   It does not print, allocate memory, or lock the statistics mutex.
3. **Handler** waits on a counting semaphore, processes events, measures
   event-to-handler reaction latency, and updates shared statistics under a
   mutex.
4. **Reporter** wakes once per second and copies the statistics under the
   same mutex. It stores snapshots in memory; output is written after the run.

The two queues are single-producer/single-consumer (SPSC) queues. The generator
is the only producer of the first queue; detection is its only consumer.
Detection is the only producer of the second queue; handler is its only
consumer. Queue capacity is fixed at compile time, so no thread allocates
memory while the experiment runs.

A counting semaphore preserves the number of pending notifications. The
queue preserves the actual event records and timestamps. The semaphore alone
would not store event data. Queue overflow is counted separately.

## 2. Requirements

- Linux with GCC and GNU make
- pthreads and POSIX semaphores
- At least two available CPUs for the default affinity settings
- For `SCHED_FIFO`, permission to use real-time scheduling (usually root or
  `CAP_SYS_NICE`)
- For the intended real-time experiment, a PREEMPT_RT kernel

## 3. Check the kernel and CPUs

```sh
uname -a
uname -v
nproc
```

The kernel version string should contain `PREEMPT_RT` for the intended
PREEMPT_RT experiment. If it does not, install and boot a suitable RT kernel
for your distribution. On Debian, the package is commonly named
`linux-image-rt-amd64`.

Give the VM at least two virtual CPUs. Record the VM configuration and host
configuration in every measurement sheet. Keep the host quiet during runs.

## 4. Build

```sh
sudo apt update
sudo apt install build-essential make
make clean
make
```

## 5. Run the baseline

The assignment requires runs of at least 60 seconds. The default is 60 seconds.

```sh
sudo ./event_handler --duration 60 --seed 123456789 --policy fifo \
  --cpu-generator 1 --cpu-processing 0
```

The FIFO priorities are:
- detection: 80
- generator: 70
- handler: 60
- reporter: 10
- main: 1

The program prints the configuration before starting and writes `results.csv`
and `snapshots.csv` after all worker threads have stopped. The PRNG seed is
printed so that the simulated sequence can be reproduced.

If your VM's available CPU IDs are not 0 and 1, change the CPU arguments.
Check the allowed CPU list with `lscpu` or `taskset -pc $$`.

## 6. Verify thread scheduling while the program runs

In terminal 1:

```sh
sudo ./event_handler --duration 60 --policy fifo
```

In terminal 2, find the process and inspect its threads:

```sh
pgrep -a event_handler
ps -T -p <PID> -o pid,tid,cls,rtprio,pri,psr,comm
chrt -p <TID>
```

Repeat `chrt -p` for the thread IDs. For FIFO threads it should report
`SCHED_FIFO` and the configured priority. The reporter and generator share
CPU 1; detection and handler share CPU 0. Thread names may be shown as the
process name because this teaching version does not set Linux thread names.

If thread creation fails with `Operation not permitted`, run with `sudo` or
grant the executable the required real-time scheduling capability. Do not
silently report a FIFO run if the threads are actually `SCHED_OTHER`.

## 7. Comparison run

The supplied comparison changes only the scheduling policy:

```sh
sudo ./event_handler --duration 60 --seed 123456789 --policy other \
  --cpu-generator 1 --cpu-processing 0
```

This run uses `SCHED_OTHER` for all application threads. Use the same VM,
CPU affinity, seed, duration, and workload as the FIFO baseline. Record the
actual policy using `chrt -p`. This is a comparison condition, not the
required FIFO baseline.

For stronger experimental practice, repeat each condition several times
(e.g. five runs), alternating the order where practical. The assignment's
minimum is one 60-second run per measurement, but repeated runs make the
conclusion more credible.

## 8. Output files

### `results.csv`
One row per handled event:
- `sequence`: generator sequence number
- `event_timestamp_ns`: event creation time on `CLOCK_MONOTONIC`
- `reaction_latency_ns`: time from event creation to handler processing
- `sensor_value`: simulated sensor reading

### `snapshots.csv`
A consistent statistics snapshot approximately once per second:
- elapsed seconds
- cumulative handled events
- cumulative generator and detection queue drops
- cumulative mean, minimum, and maximum reaction latency

The final summary is printed by the main thread after the experiment. No
worker thread performs terminal or file output.

## 9. Metrics and interpretation

- **Reaction latency** = handler start timestamp − event creation timestamp.
- **Lost events** = generator queue drops + detection-to-handler queue drops.
- **Mean latency** = sum of reaction latencies / number of handled events.
- **Maximum latency** is particularly useful for identifying scheduling
  delays and VM/host interference.

A zero drop count does not prove that the system can never lose events; it
only describes this run and this workload. A virtual machine can be paused
or delayed by its host, so distinguish guest scheduling effects from host
interference.

## 10. Measurement protocol

Before collecting data:
1. Commit the hypotheses in `measurements/` to version control.
2. Record the Git commit hash of that hypothesis-only commit.
3. Record kernel version, PREEMPT_RT status, VM vCPU count, RAM, CPU model,
   host load/conditions, compiler version, command, seed and duration.
4. Run each condition for at least 60 seconds.
5. Save output CSV files under unique names; do not overwrite earlier runs.
6. Analyze mean, median, 95th percentile, 99th percentile, maximum latency,
   handled count, and drops. The raw per-event values are in `results.csv`.

Example archiving:

```sh
mkdir -p measurements/data
cp results.csv measurements/data/fifo-results.csv
cp snapshots.csv measurements/data/fifo-snapshots.csv
```

For the comparison, use `other-results.csv` and `other-snapshots.csv`.

## 11. Limitations to discuss

This is a simulation, not a hardware interrupt driver. The generator thread
represents the source of events. The detection thread represents the short
interrupt/deferred-work boundary. A real hardware ISR must not use a normal
pthread mutex. On FreeRTOS and Zephyr, mutexes are not valid in interrupt
context; the ISR should notify a task using an RTOS-supported ISR-safe
primitive, and the task should own the mutex-protected statistics.

The ring buffers use a fixed capacity and SPSC ownership. If the design is
changed to multiple producers or consumers, this queue implementation is no
longer sufficient without additional synchronization.

The code's event-to-handler latency includes generator-to-detection queueing,
detection scheduling, handler queueing, and handler scheduling. It is not
pure ISR execution time.

## 12. Fresh-clone checklist

```sh
git clone https://github.com/schandraprakash1999-dot/realtime-event-handler.git
cd realtime-event-handler
make
sudo ./event_handler --duration 60 --seed 123456789 --policy fifo
```

Then verify:
- the kernel is PREEMPT_RT;
- the VM has at least two vCPUs;
- all threads use the expected scheduling policy and priority;
- the two output CSV files are created;
- the README and measurement records match the actual code and runs.
