#pragma once
#include <stdint.h>
#include <stdbool.h>
#include "ecu_data.h"

#define GAUGE_SLOTS 6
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
extern const uint32_t gauge_palette[8];

void gauge_config_init(void);
void gauge_config_save(void);
void gauge_config_get(unsigned slot,gauge_config_t *out);
void gauge_config_set(unsigned slot,const gauge_config_t *in);
void gauge_config_reset_slot(int slot);
float gauge_channel_read(uint8_t channel, const ecu_data_t *data);
uint8_t gauge_alarm_color(const gauge_config_t *config, float value);

bool gauge_has_alternate(uint8_t channel);
const char *gauge_unit(const gauge_config_t *c);
float gauge_convert(const gauge_config_t *c, float value);
float gauge_step(const gauge_config_t *c);
void gauge_set_unit(gauge_config_t *c, uint8_t alternate);
