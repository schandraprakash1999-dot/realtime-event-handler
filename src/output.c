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
    printf("\nFinal summary\n");
    printf("Handled events:       %llu\n", (unsigned long long)final.handled);
    printf("Generator queue drops:%llu\n", (unsigned long long)atomic_load(&dropped_generator));
    printf("Handler queue drops:  %llu\n", (unsigned long long)atomic_load(&dropped_detection));
    printf("Mean reaction latency: %.3f us\n", mean_us);
    printf("Minimum latency:       %.3f us\n", (double)final.latency_min_ns / 1000.0);
    printf("Maximum latency:       %.3f us\n", (double)final.latency_max_ns / 1000.0);
}
