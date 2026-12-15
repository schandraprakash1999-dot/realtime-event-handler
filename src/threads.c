#define _GNU_SOURCE
#include "common.h"
#include "gpio.h"

#include <stdio.h>
#include <string.h>
#include <errno.h>
#include <time.h>
#include <math.h>
#include <sched.h>
#include <unistd.h>

/* Each thread owns its own PRNG state. */
static uint32_t next_random(uint32_t *state)
{
    uint32_t x = *state;

    if (x == 0)
        x = 0x6d2b79f5u;

    x ^= x << 13;
    x ^= x >> 17;
    x ^= x << 5;

    *state = x;
    return x;
}

static int wait_semaphore(sem_t *sem)
{
    int rc;

    do {
        rc = sem_wait(sem);
    } while (rc != 0 && errno == EINTR);

    return rc;
}

void *thread_start(void *(*function)(void *), int priority, int cpu,
                   pthread_t *thread, const char *name)
{
    pthread_attr_t attr;
    pthread_attr_init(&attr);

    pthread_attr_setinheritsched(&attr, PTHREAD_EXPLICIT_SCHED);

    int policy = config.policy == POLICY_FIFO ? SCHED_FIFO : SCHED_OTHER;

    pthread_attr_setschedpolicy(&attr, policy);

    struct sched_param sp = {
        .sched_priority = policy == SCHED_FIFO ? priority : 0
    };

    pthread_attr_setschedparam(&attr, &sp);

    cpu_set_t cpuset;
    CPU_ZERO(&cpuset);
    CPU_SET(cpu, &cpuset);

    pthread_attr_setaffinity_np(&attr, sizeof(cpuset), &cpuset);

    int rc = pthread_create(thread, &attr, function, NULL);
    pthread_attr_destroy(&attr);

    if (rc != 0) {
        fprintf(stderr, "pthread_create(%s): %s\n",
                name, strerror(rc));
        return NULL;
    }

    return thread;
}

/*
 * Event producer:
 * - Simulated mode generates software events.
 * - GPIO mode receives button edge events from libgpiod.
 *
 * GPIO events use the kernel-provided CLOCK_MONOTONIC timestamp.
 */
void *generator_thread(void *unused)
{
    pthread_setname_np(pthread_self(), "Generator");
    (void)unused;

    uint32_t rng = (uint32_t)(config.seed ? config.seed : 1u);
    uint64_t sequence = 0;

    if (config.mode == MODE_GPIO) {
        printf("GPIO event producer started.\n");

        while (!atomic_load_explicit(
                   &generator_finished, memory_order_acquire)) {

            uint64_t event_timestamp;
            int rc = gpio_wait_event(&event_timestamp);

            if (rc < 0) {
                fprintf(stderr, "GPIO event reader stopped after an error.\n");
                break;
            }

            if (rc == 0)
                continue;

            if (atomic_load_explicit(
                    &generator_finished, memory_order_acquire))
                break;

            event_t event = {
                .sequence = sequence++,
                .event_ns = event_timestamp,
                .sensor_value = 1.0
            };

            if (queue_push(&generator_queue, &event)) {
                sem_post(&generator_sem);
            } else {
                atomic_fetch_add_explicit(
                    &dropped_generator, 1, memory_order_relaxed);
            }
        }

        return NULL;
    }

    /* Original simulated event generator. */
uint64_t next_release_ns = monotonic_ns();
    while (!atomic_load_explicit(
               &generator_finished, memory_order_acquire)) {

        uint64_t now = monotonic_ns();
        double seconds =
            (double)(now - experiment_start_ns) / 1e9;

        double noise =
            ((double)(next_random(&rng) % 2001u) / 1000.0) - 1.0;

        event_t event = {
            .sequence = sequence++,
            .event_ns = now,
            .sensor_value =
                sin(2.0 * 3.141592653589793 * 0.5 * seconds)
                + 0.05 * noise
        };

        if (queue_push(&generator_queue, &event)) {
            sem_post(&generator_sem);
        } else {
            atomic_fetch_add_explicit(
                &dropped_generator, 1, memory_order_relaxed);
        }

        /* Random interval: 1 to 10 milliseconds. */
        /* Configurable or random event interval. */
/* Fixed interval: absolute-time scheduling. */
if (config.interval_us > 0) {

    next_release_ns += config.interval_us * 1000ull;

    struct timespec release_time = {
        .tv_sec = (time_t)(
            next_release_ns / 1000000000ull),
        .tv_nsec = (long)(
            next_release_ns % 1000000000ull)
    };

    int rc;

    do {
        rc = clock_nanosleep(
            CLOCK_MONOTONIC,
            TIMER_ABSTIME,
            &release_time,
            NULL);
    } while (rc == EINTR);

    if (rc != 0)
        break;

} else {

    /* Preserve original random interval. */
    uint64_t delay_ns =
        (uint64_t)(1u + next_random(&rng) % 10u)
        * 1000000ull;

    struct timespec delay = {
        .tv_sec = 0,
        .tv_nsec = (long)delay_ns
    };

    while (nanosleep(&delay, &delay) != 0 &&
           errno == EINTR) {}
        }  /* Close else block */

    }      /* Close generator while loop */

    return NULL;

}  

/* Short detection stage: forward events to the deferred handler. */
void *detection_thread(void *unused)
{
     pthread_setname_np(pthread_self(), "Detection");
    (void)unused;

    for (;;) {
        if (wait_semaphore(&generator_sem) != 0)
            continue;

        event_t event;

        if (queue_pop(&generator_queue, &event)) {

            if (queue_push(&handler_queue, &event)) {
                sem_post(&handler_sem);
            } else {
                atomic_fetch_add_explicit(
                    &dropped_detection, 1, memory_order_relaxed);
            }

        } else if (atomic_load_explicit(
                       &detection_stop, memory_order_acquire)) {
            break;
        }
    }

    return NULL;
}

/*
 * Deferred handler:
 * - Simulated mode measures event-to-handler reaction latency.
 * - GPIO mode toggles the LED and measures event-to-output-response latency.
 */
void *handler_thread(void *unused)
{
     pthread_setname_np(pthread_self(), "Handler");
    (void)unused;

    for (;;) {
        if (wait_semaphore(&handler_sem) != 0)
            continue;

        event_t event;

        if (queue_pop(&handler_queue, &event)) {

            uint64_t reaction;

            if (config.mode == MODE_GPIO) {
                if (gpio_toggle_led() != 0) {
                    fprintf(stderr, "GPIO LED response failed.\n");
                }

                /* Measure after the GPIO output operation. */
                reaction = monotonic_ns() - event.event_ns;
            } else {
                /* Preserve the original simulated measurement. */
                reaction = monotonic_ns() - event.event_ns;
            }

            if (result_count < MAX_RESULTS) {
                results[result_count++] = (result_t) {
                    .sequence = event.sequence,
                    .event_ns = event.event_ns,
                    .reaction_ns = reaction,
                    .sensor_value = event.sensor_value
                };
            }

            pthread_mutex_lock(&statistics_mutex);

            statistics.handled++;

            if (statistics.handled == 1 ||
                reaction < statistics.latency_min_ns) {
                statistics.latency_min_ns = reaction;
            }

            if (reaction > statistics.latency_max_ns)
                statistics.latency_max_ns = reaction;

            statistics.latency_sum_ns += (long double)reaction;

            pthread_mutex_unlock(&statistics_mutex);

        } else if (atomic_load_explicit(
                       &handler_stop, memory_order_acquire)) {
            break;
        }
    }

    return NULL;
}

/* Periodic statistics reporter. */
void *reporter_thread(void *unused)
{
     pthread_setname_np(pthread_self(), "Reporter");
    (void)unused;

    uint64_t next = monotonic_ns() + 1000000000ull;

    while (!atomic_load_explicit(
               &reporter_stop, memory_order_acquire)) {

        uint64_t now = monotonic_ns();

        if (now < next) {
            struct timespec delay = {
                .tv_sec = (time_t)(
                    (next - now) / 1000000000ull),
                .tv_nsec = (long)(
                    (next - now) % 1000000000ull)
            };

            while (nanosleep(&delay, &delay) != 0 &&
                   errno == EINTR) {}

            continue;
        }

        statistics_t copy;

        pthread_mutex_lock(&statistics_mutex);
        copy = statistics;
        pthread_mutex_unlock(&statistics_mutex);

        if (snapshot_count < MAX_SNAPSHOTS) {
            snapshots[snapshot_count++] = (snapshot_t) {
                .elapsed_ns = monotonic_ns() - experiment_start_ns,
                .dropped_generator =
                    atomic_load_explicit(
                        &dropped_generator, memory_order_relaxed),
                .dropped_detection =
                    atomic_load_explicit(
                        &dropped_detection, memory_order_relaxed),
                .stats = copy
            };
        }

        next += 1000000000ull;
    }

    return NULL;
}
