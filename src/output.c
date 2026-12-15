#include "common.h"
#include <stdio.h>

void write_results(void) {
    FILE *f = fopen("results.csv", "w");
    if (!f) {
        perror("results.csv");
        return;
    }
    fprintf(f, "sequence,event_timestamp_ns,reaction_latency_ns,sensor_value\n");
    for (uint64_t i = 0; i < result_count; ++i) {
        fprintf(f, "%llu,%llu,%llu,%.9f\n",
                (unsigned long long)results[i].sequence,
                (unsigned long long)results[i].event_ns,
                (unsigned long long)results[i].reaction_ns,
                results[i].sensor_value);
    }
    fclose(f);

    statistics_t final;
    pthread_mutex_lock(&statistics_mutex);
    final = statistics;
    pthread_mutex_unlock(&statistics_mutex);

    f = fopen("snapshots.csv", "w");
    if (!f) {
        perror("snapshots.csv");
        return;
    }
    fprintf(f, "elapsed_seconds,handled,dropped_generator,dropped_detection,"
               "mean_latency_us,min_latency_us,max_latency_us\n");
    for (uint64_t i = 0; i < snapshot_count; ++i) {
        statistics_t *s = &snapshots[i].stats;
        double mean_us = s->handled ? (double)(s->latency_sum_ns / s->handled) / 1000.0 : 0.0;
        fprintf(f, "%.6f,%llu,%llu,%llu,%.3f,%.3f,%.3f\n",
                (double)snapshots[i].elapsed_ns / 1e9,
                (unsigned long long)s->handled,
                (unsigned long long)snapshots[i].dropped_generator,
                (unsigned long long)snapshots[i].dropped_detection,
                mean_us,
                (double)s->latency_min_ns / 1000.0,
                (double)s->latency_max_ns / 1000.0);
    }
    fclose(f);

    double mean_us = final.handled
        ? (double)(final.latency_sum_ns / final.handled) / 1000.0 : 0.0;
uint64_t gen_drops = atomic_load(&dropped_generator);
uint64_t det_drops = atomic_load(&dropped_detection);

uint64_t total_drops = gen_drops + det_drops;
uint64_t generated = final.handled + total_drops;
uint64_t unrecorded = final.handled - result_count;

double event_rate =
    (double)generated / config.duration_seconds;

double loss_percent = generated
    ? 100.0 * (double)total_drops / generated
    : 0.0;

double target_rate = config.interval_us
    ? 1000000.0 / config.interval_us
    : 0.0;
    printf("\nFinal summary\n");
printf("Generated events:      %llu\n",
       (unsigned long long)generated);

printf("Recorded events:       %llu\n",
       (unsigned long long)result_count);

printf("Total lost events:     %llu\n",
       (unsigned long long)total_drops);

printf("Event loss rate:       %.6f %%\n",
       loss_percent);

printf("Actual event rate:     %.3f events/s\n",
       event_rate);

printf("Unrecorded results:    %llu\n",
       (unsigned long long)unrecorded);

if (config.mode == MODE_SIMULATED &&
    config.interval_us > 0) {

    printf("Target event rate:     %.3f events/s\n",
           target_rate);

    printf("Target rate achieved:  %.3f %%\n",
           100.0 * event_rate / target_rate);
}

if (unrecorded > 0) {
    printf("WARNING: Result buffer exhausted.\n");
}
    printf("Handled events:       %llu\n", (unsigned long long)final.handled);
    printf("Generator queue drops:%llu\n", (unsigned long long)atomic_load(&dropped_generator));
    printf("Handler queue drops:  %llu\n", (unsigned long long)atomic_load(&dropped_detection));
    printf("Mean reaction latency: %.3f us\n", mean_us);
    printf("Minimum latency:       %.3f us\n", (double)final.latency_min_ns / 1000.0);
    printf("Maximum latency:       %.3f us\n", (double)final.latency_max_ns / 1000.0);
}
