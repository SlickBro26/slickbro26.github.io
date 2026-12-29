#include "can_interface.h"
#include "ecu_data.h"
#include "driver/twai.h"
#include "driver/gpio.h"
#include "esp_log.h"
#include "esp_timer.h"
#include "freertos/FreeRTOS.h"
#include "freertos/task.h"
#include <inttypes.h>
static const char *TAG="dash_can";
static void receive_task(void *arg) {
    (void)arg;
    uint32_t counts[4]={0}, realtime_count=0, custom_count=0;
    uint64_t groups=0;
    int64_t report=esp_timer_get_time();
    while(1) {
        twai_message_t m;
        if(twai_receive(&m,pdMS_TO_TICKS(50))==ESP_OK && !m.extd && !m.rtr) {
            if(ecu_data_decode(m.identifier,m.data,m.data_length_code,(uint32_t)(esp_timer_get_time()/1000))) {
                if(m.data_length_code==8 && m.identifier>=DASH_CAN_BASE && m.identifier<=DASH_CAN_BASE+3)
                    counts[m.identifier-DASH_CAN_BASE]++;
                else if(m.data_length_code==8 && m.identifier>=MS_REALTIME_BASE && ecu_realtime_group_supported(m.identifier-MS_REALTIME_BASE)) {
                    realtime_count++; groups |= UINT64_C(1)<<(m.identifier-MS_REALTIME_BASE);
                } else custom_count++;
            }
        }
        int64_t now=esp_timer_get_time();
        if(now-report>=2000000) {
            twai_status_info_t s;
            if(twai_get_status_info(&s)==ESP_OK) {
                ESP_LOGI(TAG,"RX/2s 1512=%" PRIu32 " 1513=%" PRIu32 " 1514=%" PRIu32 " 1515=%" PRIu32 " RT=%" PRIu32 " mask=%016" PRIx64 " custom-only=%" PRIu32 " state=%d REC=%" PRIu32 " missed=%" PRIu32,counts[0],counts[1],counts[2],counts[3],realtime_count,groups,custom_count,(int)s.state,s.rx_error_counter,s.rx_missed_count);
                if(s.state==TWAI_STATE_BUS_OFF) { ecu_data_init(); twai_initiate_recovery(); }
                else if(s.state==TWAI_STATE_STOPPED) twai_start();
            }
            for(int i=0;i<4;i++) counts[i]=0;
            realtime_count=custom_count=0; groups=0;
            report=now;
        }
    }
}
esp_err_t can_interface_init(void) {
    twai_general_config_t g=TWAI_GENERAL_CONFIG_DEFAULT(GPIO_NUM_17,GPIO_NUM_18,TWAI_MODE_NORMAL);
    g.tx_queue_len=0; g.rx_queue_len=32;
    twai_timing_config_t t=TWAI_TIMING_CONFIG_500KBITS();
    twai_filter_config_t f=TWAI_FILTER_CONFIG_ACCEPT_ALL();
    esp_err_t err=twai_driver_install(&g,&t,&f);
    if(err!=ESP_OK) return err;
    err=twai_start();
    if(err!=ESP_OK) { twai_driver_uninstall(); return err; }
    if(xTaskCreate(receive_task,"dash_can_rx",4096,NULL,5,NULL)!=pdPASS) {
        twai_stop(); twai_driver_uninstall(); return ESP_ERR_NO_MEM;
    }
    ESP_LOGI(TAG,"500 kbit/s TX=17 RX=18; ACK enabled, no application TX");
    return ESP_OK;
}
