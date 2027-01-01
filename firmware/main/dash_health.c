#include "dash_health.h"
#include "esp_app_desc.h"
#include "esp_heap_caps.h"
#include "esp_system.h"
#include "esp_timer.h"
#include "freertos/FreeRTOS.h"
#include "freertos/portmacro.h"
#include "lvgl.h"
#include <stdio.h>
#include <string.h>
#include <inttypes.h>

#ifndef DASH_BUILD_SUFFIX
#define DASH_BUILD_SUFFIX ""
#endif
typedef struct {
    uint32_t total,free,largest,peak,frag,at_ms,valid;
    uint32_t requests,loaded,refreshed,requested_page,loaded_page,refreshed_page;
    uint32_t cache,lock_timeouts,failures;
} health_t;
static portMUX_TYPE health_mux=portMUX_INITIALIZER_UNLOCKED;
static health_t live={.requested_page=UINT32_MAX,.loaded_page=UINT32_MAX,.refreshed_page=UINT32_MAX};
static uint32_t now_ms(void){return (uint32_t)(esp_timer_get_time()/1000);}
static health_t get(void){
    portENTER_CRITICAL(&health_mux);health_t copy=live;portEXIT_CRITICAL(&health_mux);return copy;
}
void dash_health_request(unsigned page){
    portENTER_CRITICAL(&health_mux);live.requests++;live.requested_page=page;portEXIT_CRITICAL(&health_mux);
}
void dash_health_loaded(unsigned page){
    portENTER_CRITICAL(&health_mux);live.loaded++;live.loaded_page=page;portEXIT_CRITICAL(&health_mux);
}
void dash_health_refreshed(void){
    portENTER_CRITICAL(&health_mux);
    live.refreshed=live.loaded;live.refreshed_page=live.loaded_page;
    portEXIT_CRITICAL(&health_mux);
}
void dash_health_lock_timeout(void){
    portENTER_CRITICAL(&health_mux);live.lock_timeouts++;portEXIT_CRITICAL(&health_mux);
}
void dash_health_failure(void){
    portENTER_CRITICAL(&health_mux);live.failures++;portEXIT_CRITICAL(&health_mux);
}
void dash_health_sample(unsigned cache_mask){
    lv_mem_monitor_t m={0};lv_mem_monitor(&m);
    uint32_t now=now_ms();
    portENTER_CRITICAL(&health_mux);
    live.total=m.total_size;live.free=m.free_size;live.largest=m.free_biggest_size;
    live.peak=m.max_used;live.frag=m.frag_pct;live.at_ms=now;live.valid=1;live.cache=cache_mask;
    portEXIT_CRITICAL(&health_mux);
}
static void put32(uint8_t *p,uint32_t n){
    for(unsigned i=0;i<4;i++)p[i]=(uint8_t)(n>>(8*i));
}
static uint32_t get32(const uint8_t *p){
    return (uint32_t)p[0]|((uint32_t)p[1]<<8)|((uint32_t)p[2]<<16)|((uint32_t)p[3]<<24);
}
static void heap_pack(uint8_t *p,uint32_t caps){
    multi_heap_info_t m={0};heap_caps_get_info(&m,caps);
    put32(p,m.total_allocated_bytes+m.total_free_bytes);
    put32(p+4,m.total_free_bytes);put32(p+8,m.total_allocated_bytes);
    put32(p+12,m.largest_free_block);
}
void dash_health_pack(uint8_t *out){
    memset(out,0,DASH_HEALTH_PACKET_LEN);
    health_t h=get();const esp_app_desc_t *app=esp_app_get_description();
    out[0]=1;out[1]=DASH_HEALTH_KIND;out[2]=0;out[3]=(uint8_t)h.valid;
    snprintf((char*)out+4,32,"%.20s%.10s",app->version,DASH_BUILD_SUFFIX);
    memcpy(out+36,app->app_elf_sha256,32);
    heap_pack(out+68,MALLOC_CAP_INTERNAL|MALLOC_CAP_8BIT);
    heap_pack(out+84,MALLOC_CAP_SPIRAM|MALLOC_CAP_8BIT);
    heap_pack(out+100,MALLOC_CAP_INTERNAL|MALLOC_CAP_DMA);
    const uint32_t values[]={h.total,h.free,h.largest,h.peak,h.frag,
        h.valid?now_ms()-h.at_ms:UINT32_MAX,h.requests,h.loaded,h.refreshed,
        h.requested_page,h.loaded_page,h.refreshed_page,h.cache,h.lock_timeouts,h.failures,
        now_ms(),(uint32_t)esp_reset_reason()};
    for(unsigned i=0;i<sizeof(values)/sizeof(values[0]);i++)put32(out+116+4*i,values[i]);
}
esp_err_t dash_health_report(dash_diag_emit_t emit,void *ctx){
    uint8_t p[DASH_HEALTH_PACKET_LEN];dash_health_pack(p);
    char line[256],sha[65];esp_err_t e;
    for(unsigned i=0;i<32;i++)snprintf(sha+2*i,3,"%02x",p[36+i]);
#define SEND(...) do{snprintf(line,sizeof(line),__VA_ARGS__);e=emit(ctx,line);if(e!=ESP_OK)return e;}while(0)
    SEND("Current build: %.31s\nCurrent ELF SHA-256: %.64s\n",(const char*)p+4,sha);
    static const char *const names[]={"Internal heap","PSRAM heap","Internal DMA subset"};
    for(unsigned i=0;i<3;i++){
        const uint8_t *m=p+68+i*16;
        SEND("%s: capacity=%" PRIu32 " free=%" PRIu32 " allocated=%" PRIu32 " largest=%" PRIu32 " bytes\n",names[i],get32(m),get32(m+4),get32(m+8),get32(m+12));
    }
    if(p[3])SEND("LVGL pool: capacity=%" PRIu32 " free=%" PRIu32 " largest=%" PRIu32 " peak=%" PRIu32 " bytes; fragmentation=%" PRIu32 "%%; sample age=%" PRIu32 " ms\n",get32(p+116),get32(p+120),get32(p+124),get32(p+128),get32(p+132),get32(p+136));
    else SEND("LVGL memory sample unavailable\n");
    SEND("This boot transitions requested/loaded/refreshed: %" PRIu32 "/%" PRIu32 "/%" PRIu32 "\nLast requested/loaded/refreshed logical page (zero based): %" PRIu32 "/%" PRIu32 "/%" PRIu32 "\n",get32(p+140),get32(p+144),get32(p+148),get32(p+152),get32(p+156),get32(p+160));
    SEND("Cached template mask: 0x%" PRIx32 "\nDisplay lock timeouts: %" PRIu32 "\nTransition failures: %" PRIu32 "\n",get32(p+164),get32(p+168),get32(p+172));
#undef SEND
    return ESP_OK;
}
