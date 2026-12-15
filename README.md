# Deferred Event Handling with POSIX Threads

A real-time event-handling project using C, POSIX threads and Linux PREEMPT_RT.

The application supports two modes:

- **Simulated mode:** Generates sensor events using a sine wave and deterministic noise.
- **GPIO mode:** Receives physical GPIO input events using the libgpiod library.

The project uses four worker threads, two SPSC ring buffers, counting semaphores and a priority-inheritance mutex.

## 1. Architecture

The application consists of four threads:

1. **Generator:** Creates simulated events every 1–10 ms and timestamps them.
2. **Detection:** Receives events from the first queue and forwards them to the handler queue.
3. **Handler:** Processes events, calculates reaction latency and updates statistics.
4. **Reporter:** Collects statistics approximately once per second.

Event flow:

```text
Generator / GPIO Input
        |
        v
   Generator Queue
        |
        v
  Detection Thread
        |
        v
    Handler Queue
        |
        v
   Handler Thread
        |
        v
 Statistics and Results
        |
        v
   Reporter Thread
```

Counting semaphores notify threads when events are available. Ring buffers store event data. A mutex protects shared statistics.

## 2. Raspberry Pi 5 Environment

- Hardware: Raspberry Pi 5
- OS: Raspberry Pi OS / Debian 13 (Trixie)
- Architecture: ARM64
- Kernel: `6.18.65+rpt-rpi-v8-rt`
- Compiler: GCC 14.2.0
- GPIO library: libgpiod 2.2.1
- CPU cores: 4

Check the system:

```bash
uname -r
nproc
```

## 3. Clone the Repository

Clone the Raspberry Pi real-time branch:

```bash
cd ~
git clone -b raspberry-pi-rt https://github.com/schandraprakash1999-dot/realtime-event-handler.git
```

Enter the project directory:

```bash
cd realtime-event-handler
```

Check the current branch:

```bash
git branch
git status
```

The active branch should be:

```text
* raspberry-pi-rt
```

To update the project later:

```bash
git pull origin raspberry-pi-rt
```

## 4. Install Dependencies and Build

Install required packages:

```bash
sudo apt update
sudo apt install build-essential git make pkg-config gpiod libgpiod-dev
```

Build the application:

```bash
make clean
make
```

## 5. Simulated Mode

Run the 60-second FIFO baseline:

```bash
sudo ./event_handler --mode simulated --duration 60 \
  --seed 123456789 --policy fifo \
  --cpu-generator 1 --cpu-processing 0
```

Run the SCHED_OTHER comparison:

```bash
sudo ./event_handler --mode simulated --duration 60 \
  --seed 123456789 --policy other \
  --cpu-generator 1 --cpu-processing 0
```

FIFO thread priorities:

| Thread | Priority |
|---|---:|
| Detection | 80 |
| Generator | 70 |
| Handler | 60 |
| Reporter | 10 |
| Main | 1 |

Verify scheduling while the program runs:

```bash
ps -T -p <PID> -o pid,tid,cls,rtprio,pri,psr,comm
chrt -p <TID>
```

## 6. Raspberry Pi GPIO Mode

GPIO configuration:

- Input: GPIO17
- Output: GPIO27
- Chip: `/dev/gpiochip0`

Run:

```bash
sudo ./event_handler --mode gpio --duration 60 --policy fifo \
  --cpu-generator 1 --cpu-processing 0 \
  --gpio-chip /dev/gpiochip0 \
  --gpio-input 17 --gpio-output 27
```
For Other Policy
```bash
sudo ./event_handler --mode gpio --duration 60 --policy other \
  --cpu-generator 1 --cpu-processing 0 \
  --gpio-chip /dev/gpiochip0 \
  --gpio-input 17 --gpio-output 27
```

GPIO input events are passed through the same detection and handler pipeline.

Use 3.3 V logic and a common ground. Never apply 5 V directly to a Raspberry Pi GPIO input.

## 7. Output and Measurements

The application creates two CSV files:

- `results.csv`: Event sequence, timestamp, reaction latency and sensor value.
- `snapshots.csv`: Periodic statistics, handled events and queue drops.

Reaction latency:

```text
Reaction latency = Handler start time - Event timestamp
```

Important metrics:

- Mean latency
- Median latency
- p95 and p99 latency
- Maximum latency
- Handled events
- Queue drops

Save measurement files separately:

```bash
mkdir -p measurements/data
cp results.csv measurements/data/fifo-results.csv
cp snapshots.csv measurements/data/fifo-snapshots.csv
```

Use different filenames for SCHED_OTHER and Raspberry Pi measurements.

## 8. Design Decisions

- Counting semaphores notify consumers.
- Fixed-capacity SPSC ring buffers store event records.
- A priority-inheritance mutex protects shared statistics.
- Detection avoids locking the statistics mutex.
- `SCHED_FIFO` provides fixed-priority real-time scheduling.

## 9. Limitations

This project is a teaching implementation of deferred event handling, not a complete hardware interrupt driver.

Simulated-mode measurements are software-generated event measurements. GPIO mode uses physical input events, but event-to-handler latency is not the same as electrical input-to-output latency measured using an oscilloscope or logic analyzer.

PREEMPT_RT and SCHED_FIFO can improve responsiveness but do not guarantee a specific worst-case latency.

## 10. Project Structure

```text
realtime-event-handler/
├── include/
├── src/
│   ├── main.c
│   ├── queues.c
│   ├── threads.c
│   ├── output.c
│   └── gpio.c
├── decisions/
├── measurements/
├── Makefile
└── README.md
```

## 11. Conclusion

This project demonstrates deferred event handling using POSIX threads, synchronization mechanisms and real-time scheduling on Raspberry Pi 5.

It compares SCHED_FIFO and SCHED_OTHER scheduling and supports both simulated events and physical GPIO input.
