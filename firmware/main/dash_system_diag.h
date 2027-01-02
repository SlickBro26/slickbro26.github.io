#pragma once
#include <stdint.h>
#define DASH_SYSTEM_DIAG_KIND 11
#define DASH_SYSTEM_DIAG_LEN 44
/* Flash metadata is read once at startup; NVS stats are sampled on main task. */
void dash_system_diag_init(void);
void dash_system_diag_sample(void);
void dash_system_diag_pack(uint8_t *out);
