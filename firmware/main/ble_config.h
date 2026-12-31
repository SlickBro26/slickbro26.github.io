#pragma once
#include <stdbool.h>
void ble_config_start(void);
bool ble_config_take_update(void);

#include <stdint.h>
uint32_t ble_config_pairing_code(void);
void ble_config_pause(bool pause);
bool ble_config_idle(void);
void ble_config_allow_pairing(bool allow);
