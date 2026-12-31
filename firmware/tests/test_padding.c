#include "dash_preferences.h"
#include <assert.h>
#include <stddef.h>
#include <stdio.h>
int main(void){
    gauge_config_t g={.channel=0,.normal_color=0,.warn_high_color=1,.danger_high_color=3,.high_enabled=true,.warn_high=10,.danger_high=100};
    slot_prefs_t p={.gauge={.smoothing=90},.alarm={{0},{.delay_ds=10}}};
    ecu_data_t d={0};engine_runtime_t e={0};gauge_runtime_t r={0};uint8_t color;
    assert(dash_filter_and_alarm(&r,&g,&p,&d,&e,0,0,&color)==0);
    assert(dash_filter_and_alarm(&r,&g,&p,&d,&e,20,100,&color)<10);
    ((unsigned char*)&g)[offsetof(gauge_config_t,min_value)-1]^=0x55;
    p.gauge.name[1]='Z';
    assert(dash_filter_and_alarm(&r,&g,&p,&d,&e,20,1100,&color)<10 && color==1);
    puts("Padding-only changes do not reset EMA or alarm timing.");
}
