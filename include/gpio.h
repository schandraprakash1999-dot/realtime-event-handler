#ifndef GPIO_H
#define GPIO_H

#include <stdint.h>

int gpio_init(const char *chip_path,
              unsigned int input_offset,
              unsigned int output_offset);

int gpio_wait_event(uint64_t *timestamp_ns);
int gpio_toggle_led(void);
void gpio_shutdown(void);

#endif
