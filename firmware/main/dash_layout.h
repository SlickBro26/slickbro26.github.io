#pragma once
#include <stdbool.h>
#include <stdint.h>

#define DASH_MAX_GAUGE_PAGES 6
#define DASH_GAUGES_PER_PAGE 4
#define DASH_LEGACY_SLOTS 6
#define DASH_TOTAL_SLOTS (DASH_MAX_GAUGE_PAGES * DASH_GAUGES_PER_PAGE)
#define DASH_LAYOUT_PACKET_LEN 12
#define DASH_LAYOUT_VERSION 1

/* Template IDs deliberately keep the four existing UI template numbers. */
typedef enum {
    DASH_VIEW_TWO, DASH_VIEW_FOUR, DASH_VIEW_IO, DASH_VIEW_CONFIG,
    DASH_VIEW_ONE, DASH_VIEW_THREE, DASH_VIEW_COUNT
} dash_view_t;

typedef struct {
    uint8_t count;
    uint8_t gauges[DASH_MAX_GAUGE_PAGES];
    uint8_t extra_fonts[DASH_MAX_GAUGE_PAGES - 2];
} dash_layout_t;

void dash_layout_defaults(dash_layout_t *out);
bool dash_layout_valid(const dash_layout_t *layout);
int dash_layout_slot(unsigned page, unsigned position);
bool dash_layout_visible(const dash_layout_t *layout, unsigned slot);
dash_view_t dash_layout_view(const dash_layout_t *layout, unsigned page);
unsigned dash_layout_remap(const dash_layout_t *old, const dash_layout_t *next, unsigned active);
unsigned dash_layout_next(const dash_layout_t *layout, unsigned page, int direction);
void dash_layout_init(void);
void dash_layout_get(dash_layout_t *out);
void dash_layout_pack(uint8_t *out);
bool dash_layout_unpack(const uint8_t *packet, unsigned length);
bool dash_layout_save_pending(void);

#define DASH_FILL_PACKET_LEN 3
#define DASH_FILL_LEFT 0
#define DASH_FILL_RIGHT 1
uint8_t dash_fill_get(unsigned slot);
bool dash_fill_unpack(unsigned slot,const uint8_t *packet,unsigned length);
void dash_fill_pack(unsigned slot,uint8_t *out);
bool dash_fill_save_pending(void);
bool dash_fill_arc_reverse(dash_view_t view,unsigned position,uint8_t direction);

#define DASH_STARTUP_KIND 10
#define DASH_STARTUP_PACKET_LEN 6
#define DASH_STARTUP_DWELL_MS 10000u
/* Fixed or last viewed gauge page. Never boot into Remote I/O or setup. */
unsigned dash_startup_page(void);
void dash_startup_pack(uint8_t *out);
bool dash_startup_unpack(const uint8_t *in,unsigned n);
void dash_startup_observe(unsigned page,uint32_t now);
bool dash_startup_tick(uint32_t now);
bool dash_startup_save_pending(void);
