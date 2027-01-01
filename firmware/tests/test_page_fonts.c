#include "page_fonts.h"
#include "nvs.h"
#include <assert.h>
#include <string.h>
#include <stdio.h>

static unsigned writes;
/* Simulate failures independently at open, set and commit. */
static unsigned fail_stage;
static uint8_t staged[DASH_PAGE_COUNT];
static bool stored;
static uint8_t persisted[DASH_PAGE_COUNT];
esp_err_t nvs_open(const char *ns,int mode,nvs_handle_t *out) {
    assert(strcmp(ns,"dash_ui")==0);
    if(mode==NVS_READWRITE && fail_stage==1) return -1;
    *out=3;return ESP_OK;
}
esp_err_t nvs_get_blob(nvs_handle_t h,const char *key,void *out,size_t *n) {
    assert(h==3 && !strcmp(key,"fonts_v1"));
    if(!stored || *n<sizeof(persisted)) return -1;
    memcpy(out,persisted,sizeof(persisted));*n=sizeof(persisted);return ESP_OK;
}
esp_err_t nvs_set_blob(nvs_handle_t h,const char *key,const void *in,size_t n) {
    assert(h==3 && !strcmp(key,"fonts_v1") && n==sizeof(persisted));
    if(fail_stage==2) return -1;
    memcpy(staged,in,n);writes++;return ESP_OK;
}
esp_err_t nvs_commit(nvs_handle_t h) {
    assert(h==3);if(fail_stage==3) return -1;
    memcpy(persisted,staged,sizeof(persisted));stored=true;return ESP_OK;
}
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
    /* A failed write must remain dirty, and the latest setting must win. */
    for(unsigned stage=1;stage<=3;stage++) {
        page_fonts_reset();page_fonts_save_pending();
        assert(page_fonts_set(0,3));fail_stage=stage;
        page_fonts_save_pending();
        fail_stage=0;unsigned previous_writes=writes;
        page_fonts_save_pending();assert(writes==previous_writes+1);
        page_fonts_save_pending();assert(writes==previous_writes+1);
        page_fonts_init();expect(3,1,1,1);
    }
    assert(page_fonts_set(0,2));fail_stage=3;page_fonts_save_pending();
    assert(page_fonts_set(0,0));fail_stage=0;page_fonts_save_pending();
    page_fonts_init();expect(0,1,1,1);
    /* RC4 preserves all four IDs and raises each target by two steps.
       The first two equal RC3's Large/Extra large; the other two extend them. */
    const unsigned roles[]={14,16,20,28,36};
    const unsigned old_large[]={16,18,22,32,40};
    const unsigned old_extra[]={18,20,26,36,48};
    const unsigned new_large[]={20,22,30,40,56};
    const unsigned new_extra[]={22,24,34,48,64};
    for(unsigned i=0;i<sizeof(roles)/sizeof(roles[0]);i++) {
        assert(page_font_target_size(roles[i],0)==old_large[i]);
        assert(page_font_target_size(roles[i],1)==old_extra[i]);
        assert(page_font_target_size(roles[i],2)==new_large[i]);
        assert(page_font_target_size(roles[i],3)==new_extra[i]);
        assert(page_font_target_size(roles[i],255)==old_extra[i]);
        assert(old_extra[i]<new_large[i] && new_large[i]<new_extra[i]);
    }
    puts("Independent page fonts, default sizing, validation, NVS persistence and reset tests passed.");
}
