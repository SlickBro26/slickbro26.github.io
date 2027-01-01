#pragma once
#include <stdint.h>
#include "dash_diag.h"
/* Versioned authenticated, read-only snapshot selected through existing prefs UUID.
 * The 184-byte packet is frozen on selection, including during ATT long reads. */
#define DASH_HEALTH_KIND 5
#define DASH_HEALTH_PACKET_LEN 184
void dash_health_request(unsigned page);
void dash_health_loaded(unsigned page);
void dash_health_refreshed(void);
void dash_health_lock_timeout(void);
void dash_health_failure(void);
void dash_health_sample(unsigned cache_mask); /* LVGL lock held */
void dash_health_pack(uint8_t *out);           /* does not call LVGL or take display lock */
esp_err_t dash_health_report(dash_diag_emit_t emit,void *ctx);
