#pragma once
#include <stdbool.h>
#include <stdint.h>
/* One controller per session. Selectors may not leak across disconnects. */
typedef struct { uint16_t conn; bool connected; uint8_t slot,custom,kind,index; } ble_session_t;
void ble_session_reset(ble_session_t *s);
bool ble_session_connect(ble_session_t *s,uint16_t conn);
bool ble_session_allowed(const ble_session_t *s,uint16_t conn,bool encrypted,bool authenticated,bool paused);
