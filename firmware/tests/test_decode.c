#include "ecu_data.h"
#include "gauge_config.h"
#include <assert.h>
#include <math.h>
#include <stdio.h>
#include <string.h>
#define NEAR(a,b) assert(fabsf((a)-(b))<0.01f)
int main(void) {
 ecu_data_t d; ecu_data_init(); ecu_data_snapshot(&d,0); assert(!d.ecu_connected && isnan(d.rpm));
 uint8_t a[]={0x07,0xd0,0x0b,0xb8,0x07,0x6c,0x01,0xf4};
 uint8_t b[]={0x0b,0xb8,0x07,0xd0,0xff,0x9c,0xff,0xce};
 uint8_t c[]={147,115,0x03,0xe8,0,0,0,0};
 uint8_t e[]={0,140,0,0,0,0,15,0};
 assert(!ecu_data_decode(1512,a,7,100));assert(!ecu_data_decode(1519,a,8,100));
 assert(ecu_data_decode(1512,a,8,100));assert(ecu_data_decode(1513,b,8,120));
 assert(ecu_data_decode(1514,c,8,120));assert(ecu_data_decode(1515,e,8,120));
 ecu_data_snapshot(&d,130);
 assert(d.ecu_connected && d.rpm==3000 && d.map_kpa==200 && d.coolant_f==190 && d.tps==50);
 NEAR(d.boost_psi,14.3116f);NEAR(d.intake_air_f,-10);NEAR(d.ignition_deg,-5);NEAR(d.pw1,3);
 NEAR(d.afr,11.5f);NEAR(d.target_afr,14.7f);NEAR(d.battery_v,14);NEAR(d.knock_retard,1.5f);assert(isnan(d.oil_pressure_psi));
 ecu_data_snapshot(&d,601);assert(d.ecu_connected && isnan(d.rpm) && isfinite(d.afr));
 ecu_data_snapshot(&d,621);assert(!d.ecu_connected && isnan(d.afr));
 /* Expanded packets 0..3, 9, 12, 13, 17, 43, 52 independently. */
 const uint8_t g0[]={0,50,0x07,0xd0,0x0b,0xb8,0x13,0x88};
 const uint8_t g1[]={0xff,0x9c,3,1,125,147,0,0};
 const uint8_t g2[]={0x03,0x84,0x07,0xd0,0xff,0x9c,0x07,0x6c};
 const uint8_t g3[]={0x01,0xf4,0,140,0,115,0,130};
 const uint8_t g9[]={0,125,0,250,0,35,0,20};
 const uint8_t g12[]={0xff,0xff,0xfc,0x18,0,0,0,100};
 const uint8_t g13[]={0x02,0x00,0x03,0xff,0,0,0,1};
 const uint8_t g17[]={0x08,0x98,0,0,55,0,0,0};
 const uint8_t g43[]={5,17,0,0,0,0,0,0xfe};
 const uint8_t g52[]={1,2,4,25,0,0,0,0};
 assert(ecu_data_decode(1512,a,8,700));
 assert(ecu_data_decode(1520,g0,8,700)); assert(ecu_data_decode(1521,g1,8,700));
 assert(ecu_data_decode(1522,g2,8,700));assert(ecu_data_decode(1523,g3,8,700));
 assert(ecu_data_decode(1529,g9,8,700));assert(ecu_data_decode(1532,g12,8,700));
 assert(ecu_data_decode(1533,g13,8,700));assert(ecu_data_decode(1537,g17,8,700));
 assert(ecu_data_decode(1563,g43,8,700));assert(ecu_data_decode(1572,g52,8,700));
 assert(!ecu_data_decode(1536,g0,8,700));assert(!ecu_data_decode(1520,g0,7,700));
 ecu_data_snapshot(&d,710);
 assert(d.ecu_connected);NEAR(d.rpm,5000);NEAR(d.pw1,2);NEAR(d.pw2,3);
 NEAR(d.ignition_deg,-10);NEAR(d.target_afr,12.5f);NEAR(d.boost_psi,110.0f*0.14503774f);
 NEAR(gauge_channel_read(8,&d),90);NEAR(gauge_channel_read(15,&d),3.5f);
 NEAR(gauge_channel_read(28,&d),130*0.14503774f);NEAR(gauge_channel_read(30,&d),-20*0.14503774f);
 NEAR(gauge_channel_read(31,&d),5);NEAR(gauge_channel_read(32,&d),17);NEAR(gauge_channel_read(40,&d),2.5f);
 NEAR(gauge_channel_read(78,&d),512);NEAR(gauge_channel_read(79,&d),1023);
 NEAR(ecu_realtime_value(&d,12,0,4,true,0.01f),-10);
 assert(isnan(gauge_channel_read(3,&d)));assert(isnan(gauge_channel_read(43,&d)));
 assert(isnan(gauge_channel_read(18,&d)));assert(ecu_injection_events_set(2));assert(!ecu_injection_events_set(1.5f));
 ecu_data_snapshot(&d,711);NEAR(gauge_channel_read(18,&d),5000*2*2/1200.0f);
 /* A custom sensor only updates after mapping; signed little endian and short DLC. */
 custom_sensor_cfg_t mapping={.id=1533,.width=2,.offset=0,.flags=1,.multiplier=0.2f,.add=-20};
 assert(ecu_custom_set(0,&mapping));ecu_data_snapshot(&d,710);assert(isnan(d.custom[0]));
 assert(ecu_data_decode(1533,g13,8,720));ecu_data_snapshot(&d,721);NEAR(gauge_channel_read(3,&d),82.4f);
 mapping=(custom_sensor_cfg_t){.id=777,.offset=1,.width=2,.flags=7,.multiplier=0.5f,.add=10};
 assert(ecu_custom_set(3,&mapping));uint8_t x[]={0,0x9c,0xff};
 assert(!ecu_data_decode(777,x,2,730));assert(ecu_data_decode(777,x,3,730));
 ecu_data_snapshot(&d,731);NEAR(gauge_channel_read(43,&d),-40);
 mapping.offset=7;assert(!ecu_custom_set(3,&mapping));
 mapping.offset=1;mapping.flags=0;assert(ecu_custom_set(3,&mapping));
 ecu_data_snapshot(&d,732);assert(isnan(gauge_channel_read(43,&d)));
 /* Freeze the actual values, including a configured custom sensor and derived duty. */
 dash_preview_t snap;dash_preview_capture(&snap,&d);
 NEAR(snap.values[0],5000);NEAR(snap.values[3],82.4f);
 NEAR(snap.values[18],5000*2*2/1200.0f);assert(isnan(snap.values[43]));
 uint8_t packet[DASH_PREVIEW_PACKET_MAX];
 for(unsigned block=0;block<DASH_PREVIEW_BLOCK_COUNT;block++){
     unsigned count=block==2?34:48;
     assert(dash_preview_pack(&snap,block,packet)==3+4*count);
     assert(packet[0]==1&&packet[1]==block&&packet[2]==count);
     for(unsigned i=0;i<count;i++){
         float unpacked;memcpy(&unpacked,packet+3+4*i,4);
         float expected=snap.values[block*48+i];
         assert(isnan(expected)?isnan(unpacked):unpacked==expected);
     }
 }
 assert(!dash_preview_pack(&snap,DASH_PREVIEW_BLOCK_COUNT,packet));
 ecu_data_snapshot(&d,2000);assert(d.ecu_connected);NEAR(d.rpm,5000);
 ecu_data_snapshot(&d,2221);assert(!d.ecu_connected && isnan(d.rpm) && isnan(d.custom[0]));
 assert(snap.values[0]==5000);NEAR(snap.values[3],82.4f); /* unchanged after expiry */
 dash_preview_capture(&snap,&d);
 for(unsigned i=0;i<GAUGE_CHANNEL_COUNT;i++)assert(isnan(snap.values[i]));
 d.rpm=9000;d.data_is_simulated=true;dash_preview_capture(&snap,&d);
 assert(isnan(snap.values[0]));
 /* Independent expiry / rollover. */
 ecu_data_init();assert(ecu_data_decode(1520,g0,8,UINT32_MAX-10));ecu_data_snapshot(&d,20);
 assert(d.ecu_connected && d.rpm==5000 && isnan(d.map_kpa));
 ecu_data_snapshot(&d,1500);assert(!d.ecu_connected && isnan(d.rpm));
 puts("decoder, expanded data, mapping, stale and wrap tests passed");return 0;
}
