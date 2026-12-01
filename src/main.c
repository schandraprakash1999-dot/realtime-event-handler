#define _GNU_SOURCE
#include "common.h"
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <errno.h>
#include <time.h>
#include <sched.h>
#include <unistd.h>

configuration_t config = {
    .duration_seconds = 60,
    .seed = 123456789u,
    .policy = POLICY_FIFO,
    .cpu_generator = 1,
    .cpu_processing = 0
};

event_queue_t generator_queue = {0};
event_queue_t handler_queue = {0};
sem_t generator_sem;
sem_t handler_sem;
pthread_mutex_t statistics_mutex;
statistics_t statistics = {0};
_Atomic bool generator_finished = false;
_Atomic bool detection_stop = false;
_Atomic bool handler_stop = false;
_Atomic bool reporter_stop = false;
_Atomic uint64_t dropped_generator = 0;
_Atomic uint64_t dropped_detection = 0;
result_t results[MAX_RESULTS];
uint64_t result_count = 0;
snapshot_t snapshots[MAX_SNAPSHOTS];
uint64_t snapshot_count = 0;
uint64_t experiment_start_ns = 0;

static void usage(const char *program) {
    printf("Usage: %s [--duration seconds] [--seed number] "
           "[--policy fifo|other] [--cpu-generator N] [--cpu-processing N]\n",
           program);
}

static int parse_args(int argc, char **argv) {
    for (int i = 1; i < argc; ++i) {
        if (!strcmp(argv[i], "--help")) {
            usage(argv[0]);
            exit(0);
        } else if (!strcmp(argv[i], "--duration") && i + 1 < argc) {
            config.duration_seconds = (unsigned)strtoul(argv[++i], NULL, 10);
        } else if (!strcmp(argv[i], "--seed") && i + 1 < argc) {
            config.seed = strtoull(argv[++i], NULL, 10);
        } else if (!strcmp(argv[i], "--policy") && i + 1 < argc) {
            const char *p = argv[++i];
            if (!strcmp(p, "fifo")) config.policy = POLICY_FIFO;
            else if (!strcmp(p, "other")) config.policy = POLICY_OTHER;
            else {
                fprintf(stderr, "Unknown policy: %s\n", p);
                return -1;
            }
        } else if (!strcmp(argv[i], "--cpu-generator") && i + 1 < argc) {
            config.cpu_generator = atoi(argv[++i]);
        } else if (!strcmp(argv[i], "--cpu-processing") && i + 1 < argc) {
            config.cpu_processing = atoi(argv[++i]);
        } else {
            usage(argv[0]);
            return -1;
        }
    }
    if (config.duration_seconds < 1 || config.duration_seconds > 3600) {
        fprintf(stderr, "Duration must be between 1 and 3600 seconds.\n");
        return -1;
    }
    if (config.cpu_generator < 0 || config.cpu_processing < 0 ||
        config.cpu_generator >= CPU_SETSIZE ||
        config.cpu_processing >= CPU_SETSIZE) {
        fprintf(stderr, "Invalid CPU number.\n");
        return -1;
    }
    return 0;
}

static int configure_main_thread(void) {
    if (config.policy == POLICY_OTHER) return 0;
    struct sched_param sp = {.sched_priority = 1};
    int rc = pthread_setschedparam(pthread_self(), SCHED_FIFO, &sp);
    if (rc != 0) {
        fprintf(stderr, "Cannot set main thread to SCHED_FIFO: %s\n", strerror(rc));
        fprintf(stderr, "Try running with sudo or grant CAP_SYS_NICE.\n");
        return -1;
    }
    return 0;
}

int main(int argc, char **argv) {
    if (parse_args(argc, argv) != 0) return 2;

    printf("Configuration: duration=%u s, seed=%llu, policy=%s, "
           "generator_cpu=%d, processing_cpu=%d\n",
           config.duration_seconds, (unsigned long long)config.seed,
           config.policy == POLICY_FIFO ? "SCHED_FIFO" : "SCHED_OTHER",
           config.cpu_generator, config.cpu_processing);

    if (configure_main_thread() != 0) return 1;

    if (sem_init(&generator_sem, 0, 0) != 0 ||
        sem_init(&handler_sem, 0, 0) != 0) {
        perror("sem_init");
        return 1;
    }

    pthread_mutexattr_t mutex_attr;
    pthread_mutexattr_init(&mutex_attr);
    int protocol_rc = pthread_mutexattr_setprotocol(&mutex_attr, PTHREAD_PRIO_INHERIT);
    if (protocol_rc != 0) {
        fprintf(stderr, "Warning: priority inheritance unavailable: %s\n",
                strerror(protocol_rc));
    }
    int mutex_rc = pthread_mutex_init(&statistics_mutex, &mutex_attr);
    pthread_mutexattr_destroy(&mutex_attr);
    if (mutex_rc != 0) {
        fprintf(stderr, "pthread_mutex_init: %s\n", strerror(mutex_rc));
        return 1;
    }

    pthread_t reporter, handler, detection, generator;
    experiment_start_ns = monotonic_ns();

    if (!thread_start(reporter_thread, 10, config.cpu_generator, &reporter, "reporter") ||
        !thread_start(handler_thread, 60, config.cpu_processing, &handler, "handler") ||
        !thread_start(detection_thread, 80, config.cpu_processing, &detection, "detection") ||
        !thread_start(generator_thread, 70, config.cpu_generator, &generator, "generator")) {
        fprintf(stderr, "Could not create/configure all threads.\n");
        return 1;
    }

    /* The main thread waits for the requested experiment duration. */
    struct timespec run_time = {
        .tv_sec = (time_t)config.duration_seconds,
        .tv_nsec = 0
    };
    while (nanosleep(&run_time, &run_time) != 0 && errno == EINTR) {}

    /* Stop in producer-to-consumer order so queues can drain safely. */
    atomic_store_explicit(&generator_finished, true, memory_order_release);
    pthread_join(generator, NULL);

    atomic_store_explicit(&detection_stop, true, memory_order_release);
    sem_post(&generator_sem);
    pthread_join(detection, NULL);

    atomic_store_explicit(&handler_stop, true, memory_order_release);
    sem_post(&handler_sem);
    pthread_join(handler, NULL);

    atomic_store_explicit(&reporter_stop, true, memory_order_release);
    pthread_join(reporter, NULL);

    write_results();

    pthread_mutex_destroy(&statistics_mutex);
    sem_destroy(&generator_sem);
    sem_destroy(&handler_sem);

    printf("Run complete. Results are in results.csv and snapshots.csv\n");
    return 0;
}
