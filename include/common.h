#ifndef COMMON_H
#define COMMON_H

#define _GNU_SOURCE
#include <stdatomic.h>
#include <stdint.h>
#include <pthread.h>
#include <semaphore.h>
#include <stdbool.h>

#define QUEUE_CAPACITY 65536u
#define MAX_RESULTS 25000000u
#define MAX_SNAPSHOTS 256u

typedef struct {
    uint64_t sequence;
    uint64_t event_ns;
    double sensor_value;
} event_t;

typedef struct {
    event_t items[QUEUE_CAPACITY];
    _Atomic uint64_t head;
    _Atomic uint64_t tail;
} event_queue_t;

typedef struct {
    uint64_t handled;
    uint64_t dropped_generator;
    uint64_t dropped_detection;
    uint64_t latency_min_ns;
    uint64_t latency_max_ns;
    long double latency_sum_ns;
} statistics_t;

typedef struct {
    uint64_t elapsed_ns;
    uint64_t dropped_generator;
    uint64_t dropped_detection;
    statistics_t stats;
} snapshot_t;

typedef struct {
    uint64_t sequence;
    uint64_t event_ns;
    uint64_t reaction_ns;
    double sensor_value;
} result_t;

typedef enum {
    POLICY_FIFO,
    POLICY_OTHER
} scheduling_policy_t;

typedef enum {
    MODE_SIMULATED,
    MODE_GPIO
} event_mode_t;

typedef struct {
    unsigned duration_seconds;
    uint64_t seed;
    scheduling_policy_t policy;
    event_mode_t mode;
    int cpu_generator;
    int cpu_processing;
    int cpu_handler;
    uint64_t interval_us;
    char gpio_chip[128];
    unsigned gpio_input;
    unsigned gpio_output;
} configuration_t;

extern configuration_t config;
extern event_queue_t generator_queue;
extern event_queue_t handler_queue;
extern sem_t generator_sem;
extern sem_t handler_sem;
extern pthread_mutex_t statistics_mutex;
extern statistics_t statistics;
extern _Atomic bool generator_finished;
extern _Atomic bool detection_stop;
extern _Atomic bool handler_stop;
extern _Atomic bool reporter_stop;
extern _Atomic uint64_t dropped_generator;
extern _Atomic uint64_t dropped_detection;
extern result_t results[MAX_RESULTS];
extern uint64_t result_count;
extern snapshot_t snapshots[MAX_SNAPSHOTS];
extern uint64_t snapshot_count;
extern uint64_t experiment_start_ns;

uint64_t monotonic_ns(void);
bool queue_push(event_queue_t *queue, const event_t *event);
bool queue_pop(event_queue_t *queue, event_t *event);
void *generator_thread(void *unused);
void *detection_thread(void *unused);
void *handler_thread(void *unused);
void *reporter_thread(void *unused);
void *thread_start(void *(*function)(void *), int priority, int cpu,
                   pthread_t *thread, const char *name);
void write_results(void);

#endif
