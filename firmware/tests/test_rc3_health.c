#include "dash_health.h"
#include "esp_app_desc.h"
#include "esp_heap_caps.h"
#include "lvgl.h"
#include <assert.h>
#include <stdio.h>
#include <string.h>
static int64_t us;
static unsigned monitors,heap_reads;
static const esp_app_desc_t app={.version="6.4",.app_elf_sha256={0x42}};
const esp_app_desc_t *esp_app_get_description(void){return &app;}
int esp_reset_reason(void){return 3;}
int64_t esp_timer_get_time(void){return us;}
void heap_caps_get_info(multi_heap_info_t *m,uint32_t caps){
    heap_reads++;
    unsigned scale=caps==3?1:caps==6?10:2;
    *m=(multi_heap_info_t){1000*scale,2000*scale,1500*scale};
}
void lv_mem_monitor(lv_mem_monitor_t *m){
    monitors++;*m=(lv_mem_monitor_t){128*1024,96*1024,70*1024,33*1024,27};
}
static uint32_t get(const uint8_t *p){return (uint32_t)p[0]|((uint32_t)p[1]<<8)|((uint32_t)p[2]<<16)|((uint32_t)p[3]<<24);}
static unsigned lines;
static esp_err_t collect(void *ctx,const char *line){
    (void)ctx;assert(strlen(line)<256);lines++;return ESP_OK;
}
int main(void){
    uint8_t b[DASH_HEALTH_PACKET_LEN];
    dash_health_pack(b);assert(!b[3]&&monitors==0&&get(b+136)==UINT32_MAX);
    assert(b[0]==1&&b[1]==5&&b[2]==0&&!strcmp((char*)b+4,"6.4-rc.3")&&b[36]==0x42);
    assert(get(b+68)==3000&&get(b+72)==2000&&get(b+76)==1000&&get(b+80)==1500);
    assert(get(b+84)==30000&&get(b+100)==6000);
    us=1000000;dash_health_request(0);dash_health_loaded(0);dash_health_refreshed();dash_health_sample(1);
    dash_health_request(2);dash_health_loaded(2);dash_health_lock_timeout();dash_health_lock_timeout();
    dash_health_failure();us=9000000;dash_health_pack(b);
    assert(b[3]&&get(b+116)==128*1024&&get(b+120)==96*1024&&get(b+124)==70*1024);
    assert(get(b+132)==27&&get(b+136)==8000&&get(b+140)==2&&get(b+144)==2&&get(b+148)==1);
    assert(get(b+152)==2&&get(b+156)==2&&get(b+160)==0&&get(b+164)==1&&get(b+168)==2&&get(b+172)==1);
    assert(get(b+176)==9000&&get(b+180)==3);
    assert(monitors==1&&heap_reads==6); /* BLE read works while display never progresses */
    assert(dash_health_report(collect,NULL)==ESP_OK&&lines>=6&&monitors==1);
    dash_health_refreshed();dash_health_sample(5);dash_health_pack(b);
    assert(get(b+148)==2&&get(b+160)==2&&get(b+164)==5&&get(b+136)==0&&monitors==2);
    puts("RC3 memory report: exact build identity, independent heap samples, stalled LVGL age and transition counters passed.");
}
