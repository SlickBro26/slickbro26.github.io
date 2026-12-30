#pragma once
#include <stdbool.h>
#include <stdint.h>
#define DASH_CAN_BASE 1512U
#define MS_REALTIME_BASE 1520U
#define MS_REALTIME_GROUPS 64U
#define DASH_CAN_TIMEOUT_MS 500U
/* 1 Hz is selectable on MS2. A slower frame must not vanish between sends. */
#define REALTIME_TIMEOUT_MS 1500U
#define DASH_BARO_KPA 101.325f
#define CUSTOM_SENSOR_COUNT 12U
/* Custom source is a standard 11-bit ID. Flags: enabled, signed, little endian.
 * Value = raw * multiplier + add; physical units match the selected gauge. */
typedef struct {
    uint16_t id;
    uint8_t offset, width, flags;
    float multiplier, add;
} custom_sensor_cfg_t;
typedef struct {
    float rpm, boost_psi, coolant_f, oil_pressure_psi, afr, intake_air_f, battery_v;
    float map_kpa, tps, target_afr, ignition_deg, pw1, pw2, ego_correction, knock_retard;
    bool ecu_connected, data_is_simulated;
    uint64_t realtime_fresh;
    uint8_t realtime[MS_REALTIME_GROUPS][8];
    float custom[CUSTOM_SENSOR_COUNT];
    float injection_events; /* actual pulses per bank per 720 crank degrees */
} ecu_data_t;
void ecu_data_init(void);
bool ecu_data_decode(uint32_t id, const uint8_t *bytes, uint8_t len, uint32_t now_ms);
void ecu_data_snapshot(ecu_data_t *out, uint32_t now_ms);
bool ecu_realtime_group_supported(unsigned group);
float ecu_realtime_value(const ecu_data_t *out, unsigned group, unsigned offset,
                         unsigned width, bool is_signed, float multiplier);
bool ecu_custom_set(unsigned index, const custom_sensor_cfg_t *cfg);
bool ecu_custom_get(unsigned index, custom_sensor_cfg_t *cfg);
/* User configuration is separate from ECU frames, survives decoder reset. */
bool ecu_injection_events_set(float events);
float ecu_injection_events_get(void);
void ecu_custom_load(void);
bool ecu_custom_save_pending(void);
/* Snapshot and clear the dirty flag under the decoder lock; restore on failed save. */
bool ecu_custom_take_pending(custom_sensor_cfg_t *slots, float *events);
void ecu_custom_retry(void);
