/* BLE gauge configuration, ESP-IDF NimBLE, protocol v2.
 * Testing only: writes are not authenticated. Do not expose safety-critical controls.
 */
#include <string.h>
#include <math.h>
#include <stdint.h>
#include <stdatomic.h>
#include "esp_log.h"
#include "freertos/FreeRTOS.h"
#include "freertos/task.h"
#include "host/ble_hs.h"
#include "host/ble_uuid.h"
#include "host/ble_gatt.h"
#include "host/ble_gap.h"
#include "host/util/util.h"
#include "nimble/nimble_port.h"
#include "nimble/nimble_port_freertos.h"
#include "gauge_config.h"
#include "page_fonts.h"
#include "dash_preferences.h"
#include "ble_config.h"

static const char *TAG = "dash_ble";
static uint8_t selected_slot;
static uint8_t addr_type;
static atomic_bool custom_dirty;
static uint8_t selected_custom;
static atomic_bool ui_dirty;

/* Custom 128-bit service and characteristics, identical in web/index.html. */
static const ble_uuid128_t svc_uuid = BLE_UUID128_INIT(0x91,0x20,0x3a,0x81,0x5b,0x67,0x4e,0x43,0x9e,0x30,0x2a,0x8e,0x11,0x00,0x00,0xa1);
static const ble_uuid128_t slot_uuid = BLE_UUID128_INIT(0x91,0x20,0x3a,0x81,0x5b,0x67,0x4e,0x43,0x9e,0x30,0x2a,0x8e,0x12,0x00,0x00,0xa1);
static const ble_uuid128_t data_uuid = BLE_UUID128_INIT(0x91,0x20,0x3a,0x81,0x5b,0x67,0x4e,0x43,0x9e,0x30,0x2a,0x8e,0x13,0x00,0x00,0xa1);

/* V15 optional custom sensor mapping; V14 gauge UUIDs and data packet unchanged. */
static const ble_uuid128_t custom_uuid = BLE_UUID128_INIT(0x91,0x20,0x3a,0x81,0x5b,0x67,0x4e,0x43,0x9e,0x30,0x2a,0x8e,0x14,0x00,0x00,0xa1);

static const ble_uuid128_t engine_uuid = BLE_UUID128_INIT(0x91,0x20,0x3a,0x81,0x5b,0x67,0x4e,0x43,0x9e,0x30,0x2a,0x8e,0x15,0x00,0x00,0xa1);

/* V6.1 independent page font characteristic; existing protocol untouched. */
static const ble_uuid128_t prefs_uuid = BLE_UUID128_INIT(0x91,0x20,0x3a,0x81,0x5b,0x67,0x4e,0x43,0x9e,0x30,0x2a,0x8e,0x17,0x00,0x00,0xa1);
static const ble_uuid128_t fonts_uuid = BLE_UUID128_INIT(0x91,0x20,0x3a,0x81,0x5b,0x67,0x4e,0x43,0x9e,0x30,0x2a,0x8e,0x16,0x00,0x00,0xa1);

/* Binary little-endian packet, exactly 34 bytes:
   version, slot, channel, normal, warnLow, dangerLow, warnHigh, dangerHigh,
   flags (bit0 low, bit1 high), alternate unit (0 native, 1 alternate), six float32 values in order
   min, max, warnLow, dangerLow, warnHigh, dangerHigh. */
#define PACKET_LEN 34
static void put_float(uint8_t *p, float value) { memcpy(p, &value, 4); }
static float get_float(const uint8_t *p) { float f; memcpy(&f, p, 4); return f; }
static void pack(uint8_t *b, uint8_t slot)
{
    gauge_config_t copy; gauge_config_get(slot,&copy);
    const gauge_config_t *c = &copy;
    b[0]=2; b[1]=slot; b[2]=c->channel;
    b[3]=c->normal_color; b[4]=c->warn_low_color; b[5]=c->danger_low_color;
    b[6]=c->warn_high_color; b[7]=c->danger_high_color;
    b[8]=(c->low_enabled?1:0)|(c->high_enabled?2:0); b[9]=c->alternate_unit;
    const float f[6]={c->min_value,c->max_value,c->warn_low,c->danger_low,c->warn_high,c->danger_high};
    for(int i=0;i<6;i++) put_float(b+10+4*i,f[i]);
}
static bool valid(const uint8_t *b)
{
    if(b[0]!=2 || b[1]>=GAUGE_SLOTS || b[2]>=GAUGE_CHANNEL_COUNT || b[8]>3) return false;
    if(b[9]>1 || (b[9] && !gauge_has_alternate(b[2]))) return false;
    for(int i=3;i<=7;i++) if(b[i]>=dash_palette_count()) return false;
    float f[6]; for(int i=0;i<6;i++){ f[i]=get_float(b+10+4*i); if(!isfinite(f[i]) || fabsf(f[i])>1000000.0f) return false; }
    return f[0]<f[1] && f[3]<=f[2] && f[4]<=f[5];
}
static int slot_access(uint16_t conn, uint16_t attr, struct ble_gatt_access_ctxt *ctxt, void *arg)
{
    (void)conn;(void)attr;(void)arg;
    if(ctxt->op==BLE_GATT_ACCESS_OP_READ_CHR) return os_mbuf_append(ctxt->om,&selected_slot,1)==0 ? 0 : BLE_ATT_ERR_INSUFFICIENT_RES;
    if(ctxt->op==BLE_GATT_ACCESS_OP_WRITE_CHR) {
        uint8_t slot; if(OS_MBUF_PKTLEN(ctxt->om)!=1 || ble_hs_mbuf_to_flat(ctxt->om,&slot,1,NULL)!=0 || slot>=GAUGE_SLOTS) return BLE_ATT_ERR_INVALID_ATTR_VALUE_LEN;
        selected_slot=slot; return 0;
    }
    return BLE_ATT_ERR_UNLIKELY;
}
static int data_access(uint16_t conn, uint16_t attr, struct ble_gatt_access_ctxt *ctxt, void *arg)
{
    (void)conn;(void)attr;(void)arg;
    if(ctxt->op==BLE_GATT_ACCESS_OP_READ_CHR) {
        uint8_t b[PACKET_LEN]; pack(b,selected_slot);
        return os_mbuf_append(ctxt->om,b,sizeof(b))==0 ? 0 : BLE_ATT_ERR_INSUFFICIENT_RES;
    }
    if(ctxt->op==BLE_GATT_ACCESS_OP_WRITE_CHR) {
        uint8_t b[PACKET_LEN];
        if(OS_MBUF_PKTLEN(ctxt->om)!=PACKET_LEN || ble_hs_mbuf_to_flat(ctxt->om,b,sizeof(b),NULL)!=0) return BLE_ATT_ERR_INVALID_ATTR_VALUE_LEN;
        if(!valid(b) || b[1]!=selected_slot) return BLE_ATT_ERR_UNLIKELY;
        gauge_config_t before, copy; gauge_config_get(selected_slot,&before);copy=before;
        gauge_config_t *c=&copy;
        c->channel=b[2];c->alternate_unit=b[9];c->normal_color=b[3];c->warn_low_color=b[4];c->danger_low_color=b[5];c->warn_high_color=b[6];c->danger_high_color=b[7];
        c->low_enabled=(b[8]&1)!=0;c->high_enabled=(b[8]&2)!=0;
        c->min_value=get_float(b+10);c->max_value=get_float(b+14);
        c->warn_low=get_float(b+18);c->danger_low=get_float(b+22);
        c->warn_high=get_float(b+26);c->danger_high=get_float(b+30);
        if(before.channel!=c->channel) dash_prefs_reset_alarms(selected_slot);
        else dash_prefs_unit_changed(selected_slot,&before,c);
        gauge_config_set(selected_slot,c);
        ui_dirty=true; /* NVS writes are deferred to app_main. */
        return 0;
    }
    return BLE_ATT_ERR_UNLIKELY;
}
/* Mapping characteristic:
 * Write 1 byte to select the mapping; read/write 16 bytes:
 * [version=1,index,flags,width,offset,reserved,id u16 LE,scale f32 LE,add f32 LE].
 * A changed mapping invalidates cached readings until its next frame arrives. */
#define CUSTOM_PACKET_LEN 16
static int custom_access(uint16_t conn,uint16_t attr,struct ble_gatt_access_ctxt *ctxt,void *arg)
{
    (void)conn;(void)attr;(void)arg;
    if(ctxt->op==BLE_GATT_ACCESS_OP_READ_CHR) {
        custom_sensor_cfg_t c;
        if(!ecu_custom_get(selected_custom,&c)) return BLE_ATT_ERR_UNLIKELY;
        uint8_t b[CUSTOM_PACKET_LEN]={1,selected_custom,c.flags,c.width,c.offset,0,
            (uint8_t)c.id,(uint8_t)(c.id>>8)};
        put_float(b+8,c.multiplier);put_float(b+12,c.add);
        return os_mbuf_append(ctxt->om,b,sizeof(b))==0 ? 0 : BLE_ATT_ERR_INSUFFICIENT_RES;
    }
    if(ctxt->op==BLE_GATT_ACCESS_OP_WRITE_CHR) {
        uint8_t b[CUSTOM_PACKET_LEN];
        unsigned n=OS_MBUF_PKTLEN(ctxt->om);
        if(n!=1 && n!=CUSTOM_PACKET_LEN) return BLE_ATT_ERR_INVALID_ATTR_VALUE_LEN;
        if(ble_hs_mbuf_to_flat(ctxt->om,b,sizeof(b),NULL)!=0) return BLE_ATT_ERR_UNLIKELY;
        if(n==1) {
            if(b[0]>=CUSTOM_SENSOR_COUNT) return BLE_ATT_ERR_UNLIKELY;
            selected_custom=b[0];return 0;
        }
        if(b[0]!=1 || b[1]!=selected_custom || b[5]!=0) return BLE_ATT_ERR_UNLIKELY;
        custom_sensor_cfg_t c={.id=(uint16_t)(b[6]|(b[7]<<8)),.offset=b[4],.width=b[3],.flags=b[2],
            .multiplier=get_float(b+8),.add=get_float(b+12)};
        if(!ecu_custom_set(b[1],&c)) return BLE_ATT_ERR_UNLIKELY;
        custom_dirty=true;
        return 0;
    }
    return BLE_ATT_ERR_UNLIKELY;
}
/* Single float32 LE: injection events per 720 crank degrees per bank.
 * This is a display calculation setting, not an ECU tuning write. */
static int engine_access(uint16_t conn,uint16_t attr,struct ble_gatt_access_ctxt *ctxt,void *arg) {
    (void)conn;(void)attr;(void)arg;
    uint8_t b[4];
    if(ctxt->op==BLE_GATT_ACCESS_OP_READ_CHR) {
        put_float(b,ecu_injection_events_get());
        return os_mbuf_append(ctxt->om,b,sizeof(b))==0?0:BLE_ATT_ERR_INSUFFICIENT_RES;
    }
    if(ctxt->op==BLE_GATT_ACCESS_OP_WRITE_CHR) {
        if(OS_MBUF_PKTLEN(ctxt->om)!=sizeof(b) || ble_hs_mbuf_to_flat(ctxt->om,b,sizeof(b),NULL)!=0)
            return BLE_ATT_ERR_INVALID_ATTR_VALUE_LEN;
        if(!ecu_injection_events_set(get_float(b))) return BLE_ATT_ERR_UNLIKELY;
        custom_dirty=true;return 0;
    }
    return BLE_ATT_ERR_UNLIKELY;
}
/* Packet [1, page1, page2, page3, page4], each level 0..3.
 * LVGL observes the shared settings in dash_ui_update; app_main saves NVS. */
static int fonts_access(uint16_t conn,uint16_t attr,struct ble_gatt_access_ctxt *ctxt,void *arg) {
    (void)conn;(void)attr;(void)arg;
    uint8_t b[PAGE_FONT_PACKET_LEN];
    if(ctxt->op==BLE_GATT_ACCESS_OP_READ_CHR) {
        page_fonts_pack(b);
        return os_mbuf_append(ctxt->om,b,sizeof(b))==0 ? 0 : BLE_ATT_ERR_INSUFFICIENT_RES;
    }
    if(ctxt->op==BLE_GATT_ACCESS_OP_WRITE_CHR) {
        if(OS_MBUF_PKTLEN(ctxt->om)!=sizeof(b) || ble_hs_mbuf_to_flat(ctxt->om,b,sizeof(b),NULL)!=0)
            return BLE_ATT_ERR_INVALID_ATTR_VALUE_LEN;
        if(!page_fonts_unpack(b,sizeof(b))) return BLE_ATT_ERR_UNLIKELY;
        return 0;
    }
    return BLE_ATT_ERR_UNLIKELY;
}
/* V6.2 multiplexed preference characteristic. Two bytes select kind/index;
 * subsequent reads/writes use an explicitly versioned record. */
static uint8_t pref_kind,pref_index;
static int prefs_access(uint16_t conn,uint16_t attr,struct ble_gatt_access_ctxt *ctxt,void *arg) {
    (void)conn;(void)attr;(void)arg;
    uint8_t b[PREF_PACKET_MAX];
    if(ctxt->op==BLE_GATT_ACCESS_OP_READ_CHR){
        unsigned n=dash_prefs_pack(pref_kind,pref_index,b);
        return n && os_mbuf_append(ctxt->om,b,n)==0?0:BLE_ATT_ERR_UNLIKELY;
    }
    if(ctxt->op==BLE_GATT_ACCESS_OP_WRITE_CHR){
        unsigned n=OS_MBUF_PKTLEN(ctxt->om);
        if(n<2 || n>sizeof(b) || ble_hs_mbuf_to_flat(ctxt->om,b,sizeof(b),NULL)!=0)return BLE_ATT_ERR_INVALID_ATTR_VALUE_LEN;
        if(n==2){
            uint8_t kind=b[0],index=b[1];
            if(!dash_prefs_pack(kind,index,b))return BLE_ATT_ERR_UNLIKELY;
            pref_kind=kind;pref_index=index;return 0;
        }
        if(b[1]!=pref_kind || b[2]!=pref_index || !dash_prefs_unpack(b,n))return BLE_ATT_ERR_UNLIKELY;
        ui_dirty=true;return 0;
    }
    return BLE_ATT_ERR_UNLIKELY;
}
static const struct ble_gatt_svc_def services[]={
    {.type=BLE_GATT_SVC_TYPE_PRIMARY,.uuid=&svc_uuid.u,.characteristics=(struct ble_gatt_chr_def[]){
        {.uuid=&slot_uuid.u,.access_cb=slot_access,.flags=BLE_GATT_CHR_F_READ|BLE_GATT_CHR_F_WRITE},
        {.uuid=&data_uuid.u,.access_cb=data_access,.flags=BLE_GATT_CHR_F_READ|BLE_GATT_CHR_F_WRITE},
        {.uuid=&custom_uuid.u,.access_cb=custom_access,.flags=BLE_GATT_CHR_F_READ|BLE_GATT_CHR_F_WRITE},
        {.uuid=&engine_uuid.u,.access_cb=engine_access,.flags=BLE_GATT_CHR_F_READ|BLE_GATT_CHR_F_WRITE},
        {.uuid=&fonts_uuid.u,.access_cb=fonts_access,.flags=BLE_GATT_CHR_F_READ|BLE_GATT_CHR_F_WRITE},
        {.uuid=&prefs_uuid.u,.access_cb=prefs_access,.flags=BLE_GATT_CHR_F_READ|BLE_GATT_CHR_F_WRITE},
        {0}
    }}, {0}
};
static void advertise(void);
static int gap_event(struct ble_gap_event *event,void *arg)
{
    (void)arg;
    if(event->type==BLE_GAP_EVENT_DISCONNECT || event->type==BLE_GAP_EVENT_ADV_COMPLETE) advertise();
    return 0;
}
static void advertise(void)
{
    struct ble_hs_adv_fields fields={0};
    fields.flags=BLE_HS_ADV_F_DISC_GEN|BLE_HS_ADV_F_BREDR_UNSUP;
    const char *name="MicroSquirt Dash";
    fields.name=(const uint8_t *)name; fields.name_len=strlen(name); fields.name_is_complete=1;
    ble_gap_adv_set_fields(&fields);
    struct ble_gap_adv_params params={0};
    params.conn_mode=BLE_GAP_CONN_MODE_UND;params.disc_mode=BLE_GAP_DISC_MODE_GEN;
    int rc=ble_gap_adv_start(addr_type,NULL,BLE_HS_FOREVER,&params,gap_event,NULL);
    if(rc) ESP_LOGW(TAG,"Advertising failed: %d",rc);
}
static void on_sync(void)
{
    int rc=ble_hs_id_infer_auto(0,&addr_type);
    if(rc==0) advertise(); else ESP_LOGE(TAG,"BLE address failed: %d",rc);
}
static void host_task(void *arg) { (void)arg; nimble_port_run(); nimble_port_freertos_deinit(); }
static void save_task(void *arg)
{
    (void)arg;
    while(1){vTaskDelay(pdMS_TO_TICKS(400));if(atomic_exchange(&custom_dirty,false)){ecu_custom_save();}}
}
void ble_config_start(void)
{
    int rc=nimble_port_init();
    if(rc!=0){ESP_LOGE(TAG,"NimBLE init failed: %d",rc);return;}
    ble_hs_cfg.sync_cb=on_sync;
    rc=ble_gatts_count_cfg(services);if(rc==0) rc=ble_gatts_add_svcs(services);
    if(rc){ESP_LOGE(TAG,"GATT init failed: %d",rc);return;}
    xTaskCreate(save_task,"ble_save",3072,NULL,3,NULL);
    nimble_port_freertos_init(host_task);
}

bool ble_config_take_update(void) { return atomic_exchange(&ui_dirty,false); }
