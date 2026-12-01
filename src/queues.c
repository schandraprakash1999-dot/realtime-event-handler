#include "common.h"
#include <time.h>

/* Monotonic time is not affected by wall-clock corrections. */
uint64_t monotonic_ns(void) {
    struct timespec ts;
    clock_gettime(CLOCK_MONOTONIC, &ts);
    return (uint64_t)ts.tv_sec * 1000000000ull + (uint64_t)ts.tv_nsec;
}

/*
 * Single-producer/single-consumer ring buffer.
 * head is written only by the producer; tail only by the consumer.
 * One slot is deliberately left unused to distinguish full from empty.
 */
bool queue_push(event_queue_t *queue, const event_t *event) {
    uint64_t head = atomic_load_explicit(&queue->head, memory_order_relaxed);
    uint64_t next = (head + 1u) % QUEUE_CAPACITY;
    uint64_t tail = atomic_load_explicit(&queue->tail, memory_order_acquire);
    if (next == tail) return false;

    queue->items[head] = *event;
    atomic_store_explicit(&queue->head, next, memory_order_release);
    return true;
}

bool queue_pop(event_queue_t *queue, event_t *event) {
    uint64_t tail = atomic_load_explicit(&queue->tail, memory_order_relaxed);
    uint64_t head = atomic_load_explicit(&queue->head, memory_order_acquire);
    if (tail == head) return false;

    *event = queue->items[tail];
    atomic_store_explicit(&queue->tail, (tail + 1u) % QUEUE_CAPACITY,
                          memory_order_release);
    return true;
}
