#include "page_fonts.h"
#include <string.h>
#include "freertos/FreeRTOS.h"
#include "freertos/portmacro.h"
#include "nvs.h"

static portMUX_TYPE mux = portMUX_INITIALIZER_UNLOCKED;
static uint8_t levels[DASH_PAGE_COUNT] = {1,1,1,1};
static bool dirty;
static bool valid(const uint8_t *v) {
    if (!v) return false;
    for (unsigned i=0;i<DASH_PAGE_COUNT;i++) if (v[i]>=PAGE_FONT_LEVEL_COUNT) return false;
    return true;
}

void page_fonts_init(void) {
    uint8_t loaded[DASH_PAGE_COUNT] = {1,1,1,1};
    uint8_t stored[DASH_PAGE_COUNT];
    nvs_handle_t h;
    if (nvs_open("dash_ui",NVS_READONLY,&h)==ESP_OK) {
        size_t n=sizeof(stored);
        if (nvs_get_blob(h,"fonts_v1",stored,&n)==ESP_OK && n==sizeof(stored) && valid(stored))
            memcpy(loaded,stored,sizeof(loaded));
        nvs_close(h);
    }
    portENTER_CRITICAL(&mux);
    memcpy(levels,loaded,sizeof(levels));
    dirty=false;
    portEXIT_CRITICAL(&mux);
}
void page_fonts_get(uint8_t *out) {
    if (!out) return;
    portENTER_CRITICAL(&mux);
    memcpy(out,levels,sizeof(levels));
    portEXIT_CRITICAL(&mux);
}
bool page_fonts_set(unsigned page,uint8_t level) {
    if (page>=DASH_PAGE_COUNT || level>=PAGE_FONT_LEVEL_COUNT) return false;
    portENTER_CRITICAL(&mux);
    if (levels[page]!=level) {levels[page]=level;dirty=true;}
    portEXIT_CRITICAL(&mux);
    return true;
}
bool page_fonts_replace(const uint8_t *v) {
    if (!valid(v)) return false;
    portENTER_CRITICAL(&mux);
    if (memcmp(levels,v,sizeof(levels))) {memcpy(levels,v,sizeof(levels));dirty=true;}
    portEXIT_CRITICAL(&mux);
    return true;
}
void page_fonts_reset(void) {
    const uint8_t defaults[DASH_PAGE_COUNT]={1,1,1,1};
    page_fonts_replace(defaults);
}
unsigned page_font_target_size(unsigned original,uint8_t level) {
    /* Shift each existing size selection by two steps, retaining its saved ID.
     * Small/Default now equal RC3 Large/Extra large; extend Large/Extra large. */
    static const unsigned px[4][4]={{16,18,20,22},{18,20,22,24},{22,26,30,34},{32,36,40,48}};
    if(level>=PAGE_FONT_LEVEL_COUNT) level=PAGE_FONT_DEFAULT;
    if(original>=36){static const unsigned single[4]={40,48,56,64};return single[level];}
    unsigned role=original>=28?3:original>=20?2:original>=16?1:0;
    return px[role][level];
}
void page_fonts_pack(uint8_t *packet) {
    if(!packet) return;
    packet[0]=PAGE_FONT_PACKET_VERSION;
    page_fonts_get(packet+1);
}
bool page_fonts_unpack(const uint8_t *p,unsigned length) {
    return p && length==PAGE_FONT_PACKET_LEN && p[0]==PAGE_FONT_PACKET_VERSION && page_fonts_replace(p+1);
}
bool page_fonts_save_pending(void) {
    uint8_t snapshot[DASH_PAGE_COUNT];
    portENTER_CRITICAL(&mux);
    bool pending=dirty;
    if (pending) {memcpy(snapshot,levels,sizeof(snapshot));dirty=false;}
    portEXIT_CRITICAL(&mux);
    if (!pending) return true;
    nvs_handle_t h;
    bool ok=false;
    if (nvs_open("dash_ui",NVS_READWRITE,&h)==ESP_OK) {
        ok=nvs_set_blob(h,"fonts_v1",snapshot,sizeof(snapshot))==ESP_OK && nvs_commit(h)==ESP_OK;
        nvs_close(h);
    }
    /* Retry the latest in-memory settings on the next main-task iteration. */
    if(!ok){portENTER_CRITICAL(&mux);dirty=true;portEXIT_CRITICAL(&mux);}
    return ok;
}
