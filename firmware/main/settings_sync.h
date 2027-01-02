#pragma once
#include <stdbool.h>
#include <stdint.h>
enum { SETTINGS_SAVED, SETTINGS_PENDING, SETTINGS_RETRY };
/* Called after an accepted BLE write; flash writes remain in app_main. */
void settings_changed(void);
uint8_t settings_status(void);
bool settings_save_pending(void);

unsigned settings_failure_count(void);
