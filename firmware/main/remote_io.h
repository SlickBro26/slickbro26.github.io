#pragma once

#include <stdbool.h>
#include <stdint.h>

#define REMOTE_IO_OUTPUT_COUNT 4

void remote_io_init(void);
bool remote_io_get_output(uint8_t index);
void remote_io_toggle_output(uint8_t index);
