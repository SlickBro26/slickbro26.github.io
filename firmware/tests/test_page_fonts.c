#include "page_fonts.h"
#include "nvs.h"
#include <assert.h>
#include <string.h>
#include <stdio.h>

static unsigned writes;
static bool stored;
static uint8_t persisted[DASH_PAGE_COUNT];
esp_err_t nvs_open(const char *ns,int mode,nvs_handle_t *out) {
    assert(strcmp(ns,"dash_ui")==0);(void)mode;*out=3;return ESP_OK;
}
esp_err_t nvs_get_blob(nvs_handle_t h,const char *key,void *out,size_t *n) {
    assert(h==3 && !strcmp(key,"fonts_v1"));
    if(!stored || *n<sizeof(persisted)) return -1;
    memcpy(out,persisted,sizeof(persisted));*n=sizeof(persisted);return ESP_OK;
}
esp_err_t nvs_set_blob(nvs_handle_t h,const char *key,const void *in,size_t n) {
    assert(h==3 && !strcmp(key,"fonts_v1") && n==sizeof(persisted));
    memcpy(persisted,in,n);stored=true;writes++;return ESP_OK;
}
esp_err_t nvs_commit(nvs_handle_t h) { assert(h==3);return ESP_OK; }
void nvs_close(nvs_handle_t h) {assert(h==3);}
static void expect(unsigned a,unsigned b,unsigned c,unsigned d) {
    uint8_t x[DASH_PAGE_COUNT];page_fonts_get(x);
    assert(x[0]==a && x[1]==b && x[2]==c && x[3]==d);
}
int main(void) {
    page_fonts_init();expect(1,1,1,1);
    page_fonts_save_pending();assert(writes==0);
    assert(page_fonts_set(1,3));expect(1,3,1,1);
    assert(!page_fonts_set(4,1));assert(!page_fonts_set(0,4));expect(1,3,1,1);
    uint8_t packet[PAGE_FONT_PACKET_LEN];page_fonts_pack(packet);
    assert(packet[0]==1 && packet[1]==1 && packet[2]==3 && packet[3]==1 && packet[4]==1);
    const uint8_t valid[]={1,0,1,2,3}, invalid[]={1,3,3,4,0}, wrong_version[]={2,0,0,0,0};
    assert(!page_fonts_unpack(invalid,sizeof(invalid)));assert(!page_fonts_unpack(wrong_version,sizeof(wrong_version)));
    assert(!page_fonts_unpack(valid,4));expect(1,3,1,1);
    assert(page_fonts_unpack(valid,sizeof(valid)));expect(0,1,2,3);
    page_fonts_save_pending();assert(writes==1);
    page_fonts_save_pending();assert(writes==1);
    page_fonts_init();expect(0,1,2,3);
    assert(page_fonts_set(0,0));page_fonts_save_pending();assert(writes==1);
    page_fonts_reset();expect(1,1,1,1);page_fonts_save_pending();assert(writes==2);
    page_fonts_init();expect(1,1,1,1);
    persisted[2]=9;page_fonts_init();expect(1,1,1,1);
    const unsigned roles[]={14,16,20,28};
    for(unsigned i=0;i<4;i++) {
        assert(page_font_target_size(roles[i],1)==roles[i]);
        assert(page_font_target_size(roles[i],0)<roles[i]);
        assert(page_font_target_size(roles[i],2)>roles[i]);
        assert(page_font_target_size(roles[i],3)>page_font_target_size(roles[i],2));
    }
    puts("Independent page fonts, default sizing, validation, NVS persistence and reset tests passed.");
}
