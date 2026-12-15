#define _GNU_SOURCE

#include "gpio.h"

#include <gpiod.h>
#include <errno.h>
#include <stdio.h>
#include <stdbool.h>
#include <stdint.h>

#define GPIO_EVENT_TIMEOUT_NS 100000000LL
#define GPIO_EVENT_BUFFER_SIZE 16

static struct gpiod_chip *chip;
static struct gpiod_line_request *input_request;
static struct gpiod_line_request *output_request;
static struct gpiod_edge_event_buffer *event_buffer;

static unsigned int input_line;
static unsigned int output_line;
static bool led_state;

static struct gpiod_line_request *
request_one_line(struct gpiod_chip *gpio_chip,
                 unsigned int offset,
                 struct gpiod_line_settings *settings)
{
    struct gpiod_line_config *line_config;
    struct gpiod_line_request *request;

    line_config = gpiod_line_config_new();
    if (!line_config) {
        perror("gpiod_line_config_new");
        return NULL;
    }

    if (gpiod_line_config_add_line_settings(
            line_config, &offset, 1, settings) < 0) {
        perror("gpiod_line_config_add_line_settings");
        gpiod_line_config_free(line_config);
        return NULL;
    }

    request = gpiod_chip_request_lines(gpio_chip, NULL, line_config);
    if (!request)
        perror("gpiod_chip_request_lines");

    gpiod_line_config_free(line_config);
    return request;
}

int gpio_init(const char *chip_path,
              unsigned int input_offset,
              unsigned int output_offset)
{
    struct gpiod_line_settings *settings;

    input_line = input_offset;
    output_line = output_offset;
    led_state = false;

    chip = gpiod_chip_open(chip_path);
    if (!chip) {
        perror("gpiod_chip_open");
        goto error;
    }

    /* Configure the button input: pull-up, falling edge, monotonic clock. */
    settings = gpiod_line_settings_new();
    if (!settings) {
        perror("gpiod_line_settings_new");
        goto error;
    }

    if (gpiod_line_settings_set_direction(
            settings, GPIOD_LINE_DIRECTION_INPUT) < 0 ||
        gpiod_line_settings_set_bias(
            settings, GPIOD_LINE_BIAS_PULL_UP) < 0 ||
        gpiod_line_settings_set_edge_detection(
            settings, GPIOD_LINE_EDGE_FALLING) < 0 ||
        gpiod_line_settings_set_event_clock(
            settings, GPIOD_LINE_CLOCK_MONOTONIC) < 0) {
        perror("Configure GPIO input");
        gpiod_line_settings_free(settings);
        goto error;
    }

    input_request = request_one_line(chip, input_line, settings);
    gpiod_line_settings_free(settings);

    if (!input_request)
        goto error;

    /* Configure the LED output, initially inactive. */
    settings = gpiod_line_settings_new();
    if (!settings) {
        perror("gpiod_line_settings_new");
        goto error;
    }

    if (gpiod_line_settings_set_direction(
            settings, GPIOD_LINE_DIRECTION_OUTPUT) < 0 ||
        gpiod_line_settings_set_output_value(
            settings, GPIOD_LINE_VALUE_INACTIVE) < 0) {
        perror("Configure GPIO output");
        gpiod_line_settings_free(settings);
        goto error;
    }

    output_request = request_one_line(chip, output_line, settings);
    gpiod_line_settings_free(settings);

    if (!output_request)
        goto error;

    event_buffer = gpiod_edge_event_buffer_new(GPIO_EVENT_BUFFER_SIZE);
    if (!event_buffer) {
        perror("gpiod_edge_event_buffer_new");
        goto error;
    }

    printf("GPIO initialized: chip=%s, input=%u, output=%u\n",
           chip_path, input_line, output_line);
    return 0;

error:
    gpio_shutdown();
    return -1;
}

/*
 * Returns:
 *   1  = event received
 *   0  = timeout or interrupted wait
 *  -1  = GPIO error
 */
int gpio_wait_event(uint64_t *timestamp_ns)
{
    int rc;
    int count;
    struct gpiod_edge_event *event;

    if (!input_request || !event_buffer || !timestamp_ns) {
        errno = EINVAL;
        return -1;
    }

    rc = gpiod_line_request_wait_edge_events(
        input_request, GPIO_EVENT_TIMEOUT_NS);

    if (rc == 0)
        return 0;

    if (rc < 0) {
        if (errno == EINTR)
            return 0;

        perror("gpiod_line_request_wait_edge_events");
        return -1;
    }

    count = gpiod_line_request_read_edge_events(
        input_request, event_buffer, 1);

    if (count < 0) {
        perror("gpiod_line_request_read_edge_events");
        return -1;
    }

    if (count == 0)
        return 0;

    event = gpiod_edge_event_buffer_get_event(event_buffer, 0);
    if (!event) {
        fprintf(stderr, "Could not retrieve GPIO edge event.\n");
        return -1;
    }

    *timestamp_ns = gpiod_edge_event_get_timestamp_ns(event);
    return 1;
}

/* Called by the deferred handler thread. */
int gpio_toggle_led(void)
{
    enum gpiod_line_value value;

    if (!output_request) {
        errno = ENODEV;
        return -1;
    }

    led_state = !led_state;
    value = led_state ? GPIOD_LINE_VALUE_ACTIVE
                      : GPIOD_LINE_VALUE_INACTIVE;

    if (gpiod_line_request_set_value(
            output_request, output_line, value) < 0) {
        perror("gpiod_line_request_set_value");
        led_state = !led_state;
        return -1;
    }

    return 0;
}

void gpio_shutdown(void)
{
    if (event_buffer) {
        gpiod_edge_event_buffer_free(event_buffer);
        event_buffer = NULL;
    }

    if (input_request) {
        gpiod_line_request_release(input_request);
        input_request = NULL;
    }

    if (output_request) {
        gpiod_line_request_release(output_request);
        output_request = NULL;
    }

    if (chip) {
        gpiod_chip_close(chip);
        chip = NULL;
    }
}
