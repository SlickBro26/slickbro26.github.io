#pragma once
#include <stdint.h>
#include <stdbool.h>
#include "ecu_data.h"

#include "dash_layout.h"

#define GAUGE_SLOTS DASH_TOTAL_SLOTS
#define GAUGE_CHANNEL_COUNT 130

typedef struct {
    uint8_t channel;
    uint8_t normal_color, warn_low_color, danger_low_color, warn_high_color, danger_high_color;
    float min_value, max_value;
    float warn_low, danger_low, warn_high, danger_high;
    bool low_enabled, high_enabled;
    uint8_t alternate_unit;
} gauge_config_t;

typedef struct {
    const char *name;
    const char *unit;
    float min_value, max_value;
    float step;
} gauge_channel_t;

extern const gauge_channel_t gauge_channels[GAUGE_CHANNEL_COUNT];
extern gauge_config_t gauge_settings[GAUGE_SLOTS];

void gauge_config_init(void);
bool gauge_config_save(void);
bool gauge_config_take_snapshot(gauge_config_t *snapshot);
void gauge_config_retry(void);
bool gauge_config_store_snapshot(const gauge_config_t *snapshot);
/* Legacy snapshot API covers exactly DASH_LEGACY_SLOTS, never the new slots. */
bool gauge_config_snapshot_valid(const gauge_config_t *snapshot);
bool gauge_config_valid(const gauge_config_t *cfg);
bool gauge_config_take_extra(unsigned slot,gauge_config_t *out);
void gauge_config_retry_extra(unsigned slot);
void gauge_config_restore_extra(unsigned slot,const gauge_config_t *cfg);
void gauge_config_get(unsigned slot,gauge_config_t *out);
void gauge_config_set(unsigned slot,const gauge_config_t *in);
void gauge_config_defaults(uint8_t channel,gauge_config_t *out);
void gauge_config_reset_slot(int slot);
float gauge_channel_read(uint8_t channel, const ecu_data_t *data);

bool gauge_has_alternate(uint8_t channel);
const char *gauge_unit(const gauge_config_t *c);
float gauge_convert(const gauge_config_t *c, float value);
float gauge_step(const gauge_config_t *c);
void gauge_set_unit(gauge_config_t *c, uint8_t alternate);

/* Frozen native-unit channel readings, including custom/derived channels. */
#define DASH_PREVIEW_BLOCK_CHANNELS 48
#define DASH_PREVIEW_BLOCK_COUNT ((GAUGE_CHANNEL_COUNT+DASH_PREVIEW_BLOCK_CHANNELS-1)/DASH_PREVIEW_BLOCK_CHANNELS)
#define DASH_PREVIEW_PACKET_MAX (3+4*DASH_PREVIEW_BLOCK_CHANNELS)
typedef struct {float values[GAUGE_CHANNEL_COUNT];} dash_preview_t;
void dash_preview_capture(dash_preview_t *out,const ecu_data_t *data);
unsigned dash_preview_pack(const dash_preview_t *snapshot,unsigned block,uint8_t *out);
