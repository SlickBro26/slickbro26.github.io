#pragma once
#include "gauge_config.h"
#include <stddef.h>

#define DASH_NAME_LEN 16
#define DASH_PALETTE_MAX 16
#define DASH_PALETTE_DEFAULT 8
#define PREF_PACKET_MAX 25
enum { PREF_GAUGE, PREF_ALARM, PREF_ALIAS, PREF_PALETTE, PREF_BRIGHTNESS };
enum { UNIT_ORIGINAL, UNIT_HIDDEN, UNIT_BELOW, UNIT_BESIDE };
enum { CMP_GT, CMP_LT, CMP_GE, CMP_LE, CMP_EQ, CMP_NE };
typedef struct {
    uint8_t smoothing, precision, placement; /* precision 255 = auto */
    char name[DASH_NAME_LEN];
} gauge_prefs_t;
typedef struct {
    uint8_t channel, op;
    float value; /* native channel units */
} alarm_condition_t;
typedef struct {
    uint8_t count, use_or;
    uint16_t delay_ds, grace_ds;
    float hysteresis; /* difference in displayed gauge units */
    alarm_condition_t condition[2];
} alarm_prefs_t;
typedef struct {
    uint8_t day, night, active; /* 0 day, 1 night */
} brightness_prefs_t;
typedef struct {
    gauge_prefs_t gauge;
    alarm_prefs_t alarm[2]; /* low, high */
    char title[32];
} slot_prefs_t;
void dash_prefs_init(void);
#define DASH_PROFILE_KIND 9
#define DASH_PROFILE_PACKET_LEN 80
#define DASH_PALETTE_COUNT_KIND 13
/* Initialized after legacy settings and page layout; failure must prevent OTA confirmation. */
bool dash_profiles_init(const dash_layout_t *layout);
bool dash_profiles_save_pending(void);
unsigned dash_profile_pack(unsigned channel,uint8_t *out);
bool dash_profile_unpack(const uint8_t *packet,unsigned length);
bool dash_palette_resize(unsigned count);
void dash_config_get_slot(unsigned slot,gauge_config_t *out);
bool dash_gauge_profile_bundle_apply(unsigned slot,const gauge_config_t *cfg,const uint8_t *g,const uint8_t *low,const uint8_t *high);
bool dash_prefs_save_pending(void);
/* Main writer: recoverable combined gauge/preferences save. */
bool dash_config_save_pending(void);
void dash_prefs_slot(unsigned slot, unsigned ch, slot_prefs_t *out);
void dash_slot_snapshot(unsigned slot,gauge_config_t *cfg,slot_prefs_t *out);
bool dash_gauge_bundle_apply(unsigned slot,const gauge_config_t *cfg,const uint8_t *g,const uint8_t *low,const uint8_t *high);
unsigned dash_palette_count(void);
uint32_t dash_palette_rgb(unsigned index);
void dash_brightness_get(brightness_prefs_t *out);
void dash_brightness_toggle(void);
/* Packet: [1, kind, index, payload...]; selection handled by BLE. */
unsigned dash_prefs_pack(uint8_t kind,uint8_t index,uint8_t *out);
bool dash_prefs_unpack(const uint8_t *p,unsigned n);
void dash_prefs_unit_changed(unsigned slot,const gauge_config_t *old,const gauge_config_t *next);
void dash_prefs_reset_alarms(unsigned slot);
void dash_config_edit_slot(unsigned slot,const gauge_config_t *next);
typedef struct { bool pending, active; uint32_t since; } alarm_state_t;
typedef struct {
    bool initialized;
    gauge_config_t config;
    slot_prefs_t prefs;
    float filtered;
    alarm_state_t alarm[2][2];
} gauge_runtime_t;
typedef struct { bool running; uint32_t since; } engine_runtime_t;
void dash_engine_update(engine_runtime_t *state,float rpm,uint32_t now);
float dash_filter_and_alarm(gauge_runtime_t *r,const gauge_config_t *c,
    const slot_prefs_t *p,const ecu_data_t *data,const engine_runtime_t *engine,
    float raw,uint32_t now,uint8_t *color);
unsigned dash_precision(const gauge_config_t *c,const gauge_prefs_t *p);
const char *dash_display_unit(const gauge_config_t *c);
void dash_format_reading(char *out,size_t n,const gauge_config_t *c,const gauge_prefs_t *p,float value,bool beside);
