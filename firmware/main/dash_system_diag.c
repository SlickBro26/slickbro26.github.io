#include "dash_system_diag.h"
#include "settings_sync.h"
#include "esp_heap_caps.h"
#include "esp_ota_ops.h"
#include "esp_image_format.h"
#include "nvs.h"
#include "freertos/FreeRTOS.h"
#include "freertos/portmacro.h"
#include <string.h>

static portMUX_TYPE mux=portMUX_INITIALIZER_UNLOCKED;
static uint32_t image_size,slot_size,nvs_used,nvs_free,nvs_total,nvs_namespaces;
static bool nvs_valid,image_valid;
static void put32(uint8_t *p,uint32_t value){
    for(unsigned i=0;i<4;i++)p[i]=(uint8_t)(value>>(8*i));
}
void dash_system_diag_init(void){
    const esp_partition_t *part=esp_ota_get_running_partition();
    if(part){
        slot_size=part->size;
        esp_partition_pos_t pos={.offset=part->address,.size=part->size};
        esp_image_metadata_t meta={0};
        if(esp_image_get_metadata(&pos,&meta)==ESP_OK&&meta.image_len>0&&meta.image_len<=slot_size){
            image_size=meta.image_len;image_valid=true;
        }
    }
    dash_system_diag_sample();
}
void dash_system_diag_sample(void){
    nvs_stats_t stats={0};
    bool valid=nvs_get_stats(NULL,&stats)==ESP_OK;
    portENTER_CRITICAL(&mux);
    nvs_valid=valid;nvs_used=stats.used_entries;nvs_free=stats.free_entries;
    nvs_total=stats.total_entries;nvs_namespaces=stats.namespace_count;
    portEXIT_CRITICAL(&mux);
}
void dash_system_diag_pack(uint8_t *out){
    memset(out,0,DASH_SYSTEM_DIAG_LEN);out[0]=1;out[1]=DASH_SYSTEM_DIAG_KIND;out[2]=0;
    portENTER_CRITICAL(&mux);
    out[3]=(nvs_valid?1:0)|(image_valid?2:0);
    uint32_t values[]={nvs_used,nvs_free,nvs_total,nvs_namespaces,image_size,slot_size};
    portEXIT_CRITICAL(&mux);
    for(unsigned i=0;i<6;i++)put32(out+4+4*i,values[i]);
    put32(out+28,heap_caps_get_minimum_free_size(MALLOC_CAP_INTERNAL|MALLOC_CAP_8BIT));
    put32(out+32,heap_caps_get_minimum_free_size(MALLOC_CAP_SPIRAM|MALLOC_CAP_8BIT));
    put32(out+36,heap_caps_get_minimum_free_size(MALLOC_CAP_INTERNAL|MALLOC_CAP_DMA));
    put32(out+40,settings_failure_count());
}
