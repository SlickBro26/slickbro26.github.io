#include "remote_io.h"

static bool output_state[REMOTE_IO_OUTPUT_COUNT];

void remote_io_init(void)
{
    for (int i = 0; i < REMOTE_IO_OUTPUT_COUNT; ++i) {
        output_state[i] = false;
    }
}

bool remote_io_get_output(uint8_t index)
{
    if (index >= REMOTE_IO_OUTPUT_COUNT) return false;
    return output_state[index];
}

void remote_io_toggle_output(uint8_t index)
{
    if (index < REMOTE_IO_OUTPUT_COUNT) {
        /* UI simulation only. No GPIO or vehicle output is driven. */
        output_state[index] = !output_state[index];
    }
}
