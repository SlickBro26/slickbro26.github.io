#pragma once
#include <stdbool.h>
#include <stdint.h>

#define DASH_PAGE_COUNT 4
#define PAGE_FONT_LEVEL_COUNT 4
#define PAGE_FONT_DEFAULT 1
#define PAGE_FONT_PACKET_VERSION 1
#define PAGE_FONT_PACKET_LEN (1 + DASH_PAGE_COUNT)

/* Level IDs unchanged: 0 small, 1 default, 2 large, 3 extra large. RC4 raises all targets. */
void page_fonts_init(void);
void page_fonts_get(uint8_t *levels);
bool page_fonts_set(unsigned page, uint8_t level);
bool page_fonts_replace(const uint8_t *levels);
void page_fonts_reset(void);
/* Requested size for the original UI font roles (14, 16, 20, 28 px) and new 36 px single-gauge role. */
unsigned page_font_target_size(unsigned original, uint8_t level);
/* Wire protocol is independent of existing gauge/BLE config packet. */
void page_fonts_pack(uint8_t *packet);
bool page_fonts_unpack(const uint8_t *packet, unsigned length);
/* Single writer: called in the main app task, outside LVGL and BLE callbacks. */
bool page_fonts_save_pending(void);
