/* BLE gauge configuration, ESP-IDF NimBLE. Authenticated/encrypted links only. */
#include <string.h>
#include <math.h>
#include <stdint.h>
#include <stdatomic.h>
#include "esp_log.h"
#include "esp_timer.h"
#include "freertos/FreeRTOS.h"
#include "freertos/task.h"
#include "host/ble_hs.h"
#include "host/ble_uuid.h"
#include "host/ble_gatt.h"
#include "services/gatt/ble_svc_gatt.h"
#include "host/ble_gap.h"
#include "host/ble_sm.h"
#include "host/ble_store.h"
#include "esp_random.h"
#include "host/util/util.h"
#include "nimble/nimble_port.h"
#include "nimble/nimble_port_freertos.h"
#include "gauge_config.h"
#include "page_fonts.h"
#include "dash_layout.h"
#include "dash_preferences.h"
#include "dash_system_diag.h"
#include "ble_config.h"
#include "ble_session.h"
#include "ota_credentials.h"
#include "settings_sync.h"
#include "dash_health.h"

/* ESP-IDF's native NimBLE bond store; backed by NVS when enabled. */
void ble_store_config_init(void);

static const char *TAG = "dash_ble";
static ble_session_t session;
static uint8_t addr_type;
static atomic_bool paused,pairing_allowed;
static atomic_uint accesses, pairing_code;
static atomic_bool ui_dirty;
static dash_preview_t connection_preview;
static uint8_t preview_block;
static uint8_t health_packet[DASH_HEALTH_PACKET_LEN];
static uint8_t system_diag_packet[DASH_SYSTEM_DIAG_LEN];
#define PREF_PROFILE_BUNDLE 12
#define PROFILE_BUNDLE_LEN (3+34+22+25+25)
/* Existing authenticated preference UUID remains discoverable on a bonded
   Android phone with cached pre-V6.4 attributes. New selectors do not change
   any existing record, and avoid forcing the owner to forget their bond. */
enum { PREF_LAYOUT_BRIDGE=6,PREF_FILL_BRIDGE=7,PREF_SNAPSHOT_BRIDGE=8 };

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

static const ble_uuid128_t bundle_uuid = BLE_UUID128_INIT(0x91,0x20,0x3a,0x81,0x5b,0x67,0x4e,0x43,0x9e,0x30,0x2a,0x8e,0x18,0x00,0x00,0xa1);
static const ble_uuid128_t password_uuid = BLE_UUID128_INIT(0x91,0x20,0x3a,0x81,0x5b,0x67,0x4e,0x43,0x9e,0x30,0x2a,0x8e,0x19,0x00,0x00,0xa1);
static const ble_uuid128_t save_uuid = BLE_UUID128_INIT(0x91,0x20,0x3a,0x81,0x5b,0x67,0x4e,0x43,0x9e,0x30,0x2a,0x8e,0x1a,0x00,0x00,0xa1);

static const ble_uuid128_t layout_uuid = BLE_UUID128_INIT(0x91,0x20,0x3a,0x81,0x5b,0x67,0x4e,0x43,0x9e,0x30,0x2a,0x8e,0x1b,0x00,0x00,0xa1);

static const ble_uuid128_t fill_uuid = BLE_UUID128_INIT(0x91,0x20,0x3a,0x81,0x5b,0x67,0x4e,0x43,0x9e,0x30,0x2a,0x8e,0x1c,0x00,0x00,0xa1);
static const ble_uuid128_t snapshot_uuid = BLE_UUID128_INIT(0x91,0x20,0x3a,0x81,0x5b,0x67,0x4e,0x43,0x9e,0x30,0x2a,0x8e,0x1d,0x00,0x00,0xa1);

static int fill_access(uint16_t conn,uint16_t attr,struct ble_gatt_access_ctxt *ctxt,void *arg) {
    (void)conn;(void)attr;(void)arg;
    uint8_t b[DASH_FILL_PACKET_LEN];
    if(ctxt->op==BLE_GATT_ACCESS_OP_READ_CHR){
        dash_fill_pack(session.slot,b);
        return os_mbuf_append(ctxt->om,b,sizeof(b))==0?0:BLE_ATT_ERR_INSUFFICIENT_RES;
    }
    if(ctxt->op==BLE_GATT_ACCESS_OP_WRITE_CHR){
        if(OS_MBUF_PKTLEN(ctxt->om)!=sizeof(b)||ble_hs_mbuf_to_flat(ctxt->om,b,sizeof(b),NULL)!=0)
            return BLE_ATT_ERR_INVALID_ATTR_VALUE_LEN;
        if(!dash_fill_unpack(session.slot,b,sizeof(b)))return BLE_ATT_ERR_UNLIKELY;
        settings_changed();ui_dirty=true;return 0;
    }
    return BLE_ATT_ERR_UNLIKELY;
}
static int snapshot_access(uint16_t conn,uint16_t attr,struct ble_gatt_access_ctxt *ctxt,void *arg) {
    (void)conn;(void)attr;(void)arg;
    if(ctxt->op==BLE_GATT_ACCESS_OP_READ_CHR){
        uint8_t b[DASH_PREVIEW_PACKET_MAX];
        unsigned n=dash_preview_pack(&connection_preview,preview_block,b);
        return n && os_mbuf_append(ctxt->om,b,n)==0?0:BLE_ATT_ERR_INSUFFICIENT_RES;
    }
    if(ctxt->op==BLE_GATT_ACCESS_OP_WRITE_CHR){
        uint8_t block;
        if(OS_MBUF_PKTLEN(ctxt->om)!=1||ble_hs_mbuf_to_flat(ctxt->om,&block,1,NULL)!=0)
            return BLE_ATT_ERR_INVALID_ATTR_VALUE_LEN;
        if(block>=DASH_PREVIEW_BLOCK_COUNT)return BLE_ATT_ERR_UNLIKELY;
        preview_block=block;return 0;
    }
    return BLE_ATT_ERR_UNLIKELY;
}

static int layout_access(uint16_t conn,uint16_t attr,struct ble_gatt_access_ctxt *ctxt,void *arg) {
    (void)conn;(void)attr;(void)arg;
    uint8_t b[DASH_LAYOUT_PACKET_LEN];
    if(ctxt->op==BLE_GATT_ACCESS_OP_READ_CHR) {
        dash_layout_pack(b);
        return os_mbuf_append(ctxt->om,b,sizeof(b))==0?0:BLE_ATT_ERR_INSUFFICIENT_RES;
    }
    if(ctxt->op==BLE_GATT_ACCESS_OP_WRITE_CHR) {
        if(OS_MBUF_PKTLEN(ctxt->om)!=sizeof(b)||ble_hs_mbuf_to_flat(ctxt->om,b,sizeof(b),NULL)!=0)
            return BLE_ATT_ERR_INVALID_ATTR_VALUE_LEN;
        if(!dash_layout_unpack(b,sizeof(b)))return BLE_ATT_ERR_UNLIKELY;
        settings_changed();ui_dirty=true;return 0;
    }
    return BLE_ATT_ERR_UNLIKELY;
}

/* Binary little-endian packet, exactly 34 bytes:
   version, slot, channel, normal, warnLow, dangerLow, warnHigh, dangerHigh,
   flags (bit0 low, bit1 high), alternate unit (0 native, 1 alternate), six float32 values in order
   min, max, warnLow, dangerLow, warnHigh, dangerHigh. */
#define PACKET_LEN 34
static void put_float(uint8_t *p, float value) { memcpy(p, &value, 4); }
static float get_float(const uint8_t *p) { float f; memcpy(&f, p, 4); return f; }
static void pack(uint8_t *b, uint8_t slot)
{
    gauge_config_t copy; dash_config_get_slot(slot,&copy);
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
static void decode_base(const uint8_t *b,gauge_config_t *c) {
    *c=(gauge_config_t){.channel=b[2],.alternate_unit=b[9],.normal_color=b[3],
        .warn_low_color=b[4],.danger_low_color=b[5],.warn_high_color=b[6],.danger_high_color=b[7],
        .low_enabled=(b[8]&1)!=0,.high_enabled=(b[8]&2)!=0,
        .min_value=get_float(b+10),.max_value=get_float(b+14),.warn_low=get_float(b+18),
        .danger_low=get_float(b+22),.warn_high=get_float(b+26),.danger_high=get_float(b+30)};
}
static int slot_access(uint16_t conn, uint16_t attr, struct ble_gatt_access_ctxt *ctxt, void *arg)
{
    (void)conn;(void)attr;(void)arg;
    if(ctxt->op==BLE_GATT_ACCESS_OP_READ_CHR) return os_mbuf_append(ctxt->om,&session.slot,1)==0 ? 0 : BLE_ATT_ERR_INSUFFICIENT_RES;
    if(ctxt->op==BLE_GATT_ACCESS_OP_WRITE_CHR) {
        uint8_t slot; if(OS_MBUF_PKTLEN(ctxt->om)!=1 || ble_hs_mbuf_to_flat(ctxt->om,&slot,1,NULL)!=0 || slot>=GAUGE_SLOTS) return BLE_ATT_ERR_INVALID_ATTR_VALUE_LEN;
        session.slot=slot; return 0;
    }
    return BLE_ATT_ERR_UNLIKELY;
}
static int data_access(uint16_t conn, uint16_t attr, struct ble_gatt_access_ctxt *ctxt, void *arg)
{
    (void)conn;(void)attr;(void)arg;
    if(ctxt->op==BLE_GATT_ACCESS_OP_READ_CHR) {
        uint8_t b[PACKET_LEN]; pack(b,session.slot);
        return os_mbuf_append(ctxt->om,b,sizeof(b))==0 ? 0 : BLE_ATT_ERR_INSUFFICIENT_RES;
    }
    if(ctxt->op==BLE_GATT_ACCESS_OP_WRITE_CHR) {
        uint8_t b[PACKET_LEN];
        if(OS_MBUF_PKTLEN(ctxt->om)!=PACKET_LEN || ble_hs_mbuf_to_flat(ctxt->om,b,sizeof(b),NULL)!=0) return BLE_ATT_ERR_INVALID_ATTR_VALUE_LEN;
        if(!valid(b) || b[1]!=session.slot) return BLE_ATT_ERR_UNLIKELY;
        gauge_config_t copy;
        gauge_config_t *c=&copy;decode_base(b,c);
        dash_config_edit_slot(session.slot,c);
        settings_changed();ui_dirty=true; /* NVS writes are deferred to app_main. */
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
        if(!ecu_custom_get(session.custom,&c)) return BLE_ATT_ERR_UNLIKELY;
        uint8_t b[CUSTOM_PACKET_LEN]={1,session.custom,c.flags,c.width,c.offset,0,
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
            session.custom=b[0];return 0;
        }
        if(b[0]!=1 || b[1]!=session.custom || b[5]!=0) return BLE_ATT_ERR_UNLIKELY;
        custom_sensor_cfg_t c={.id=(uint16_t)(b[6]|(b[7]<<8)),.offset=b[4],.width=b[3],.flags=b[2],
            .multiplier=get_float(b+8),.add=get_float(b+12)};
        if(!ecu_custom_set(b[1],&c)) return BLE_ATT_ERR_UNLIKELY;
        settings_changed();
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
        settings_changed();return 0;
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
        settings_changed();return 0;
    }
    return BLE_ATT_ERR_UNLIKELY;
}
/* V6.2 multiplexed preference characteristic. Two bytes select kind/index;
 * subsequent reads/writes use an explicitly versioned record. */

static int prefs_access(uint16_t conn,uint16_t attr,struct ble_gatt_access_ctxt *ctxt,void *arg) {
    uint8_t b[PROFILE_BUNDLE_LEN];
    if(ctxt->op==BLE_GATT_ACCESS_OP_READ_CHR){
        switch(session.kind){
        case DASH_HEALTH_KIND:
            return os_mbuf_append(ctxt->om,health_packet,sizeof(health_packet))==0?0:BLE_ATT_ERR_INSUFFICIENT_RES;
        case PREF_LAYOUT_BRIDGE:return layout_access(conn,attr,ctxt,arg);
        case PREF_FILL_BRIDGE:return fill_access(conn,attr,ctxt,arg);
        case DASH_SYSTEM_DIAG_KIND:return os_mbuf_append(ctxt->om,system_diag_packet,sizeof(system_diag_packet))==0?0:BLE_ATT_ERR_INSUFFICIENT_RES;
        case DASH_PROFILE_KIND:{unsigned len=dash_profile_pack(session.index,b);return len&&os_mbuf_append(ctxt->om,b,len)==0?0:BLE_ATT_ERR_UNLIKELY;}
        case DASH_STARTUP_KIND:dash_startup_pack(b);return os_mbuf_append(ctxt->om,b,DASH_STARTUP_PACKET_LEN)==0?0:BLE_ATT_ERR_INSUFFICIENT_RES;
        case DASH_PALETTE_COUNT_KIND:b[0]=1;b[1]=DASH_PALETTE_COUNT_KIND;b[2]=0;b[3]=(uint8_t)dash_palette_count();
            return os_mbuf_append(ctxt->om,b,4)==0?0:BLE_ATT_ERR_INSUFFICIENT_RES;
        case PREF_SNAPSHOT_BRIDGE:
            preview_block=session.index;return snapshot_access(conn,attr,ctxt,arg);
        default:break;
        }
        unsigned n=dash_prefs_pack(session.kind,session.index,b);
        return n && os_mbuf_append(ctxt->om,b,n)==0?0:BLE_ATT_ERR_UNLIKELY;
    }
    if(ctxt->op==BLE_GATT_ACCESS_OP_WRITE_CHR){
        unsigned n=OS_MBUF_PKTLEN(ctxt->om);
        if(n<2 || n>sizeof(b) || ble_hs_mbuf_to_flat(ctxt->om,b,sizeof(b),NULL)!=0)return BLE_ATT_ERR_INVALID_ATTR_VALUE_LEN;
        if(n==2){
            uint8_t kind=b[0],index=b[1];
            switch(kind){
            case DASH_HEALTH_KIND:
                if(index!=0)return BLE_ATT_ERR_UNLIKELY;
                dash_health_pack(health_packet);break;
            case DASH_SYSTEM_DIAG_KIND:
                if(index!=0)return BLE_ATT_ERR_UNLIKELY;
                dash_system_diag_pack(system_diag_packet);break;
            case DASH_PROFILE_KIND:
                if(index>=GAUGE_CHANNEL_COUNT)return BLE_ATT_ERR_UNLIKELY;
                break;
            case PREF_PROFILE_BUNDLE:
                if(index>=GAUGE_SLOTS)return BLE_ATT_ERR_UNLIKELY;
                break;
            case DASH_STARTUP_KIND:case DASH_PALETTE_COUNT_KIND:
            case PREF_LAYOUT_BRIDGE:case PREF_FILL_BRIDGE:
                if(index!=0)return BLE_ATT_ERR_UNLIKELY;
                break;
            case PREF_SNAPSHOT_BRIDGE:
                if(index>=DASH_PREVIEW_BLOCK_COUNT)return BLE_ATT_ERR_UNLIKELY;
                break;
            default:if(!dash_prefs_pack(kind,index,b))return BLE_ATT_ERR_UNLIKELY;
            }
            session.kind=kind;session.index=index;return 0;
        }
        switch(session.kind){
        case DASH_HEALTH_KIND:case PREF_SNAPSHOT_BRIDGE:return BLE_ATT_ERR_WRITE_NOT_PERMITTED;
        case DASH_SYSTEM_DIAG_KIND:return BLE_ATT_ERR_WRITE_NOT_PERMITTED;
        case DASH_PROFILE_KIND:
            if(n!=DASH_PROFILE_PACKET_LEN||b[2]!=session.index||!dash_profile_unpack(b,n))return BLE_ATT_ERR_UNLIKELY;
            settings_changed();ui_dirty=true;return 0;
        case DASH_STARTUP_KIND:
            if(!dash_startup_unpack(b,n))return BLE_ATT_ERR_UNLIKELY;
            settings_changed();return 0;
        case DASH_PALETTE_COUNT_KIND:
            if(n!=4||b[0]!=1||b[1]!=DASH_PALETTE_COUNT_KIND||b[2]!=0||!dash_palette_resize(b[3]))return BLE_ATT_ERR_UNLIKELY;
            settings_changed();ui_dirty=true;return 0;
        case PREF_PROFILE_BUNDLE:{
            if(n!=PROFILE_BUNDLE_LEN||b[0]!=1||b[1]!=PREF_PROFILE_BUNDLE||b[2]!=session.index||b[4]!=session.index||!valid(b+3))return BLE_ATT_ERR_UNLIKELY;
            gauge_config_t cfg;decode_base(b+3,&cfg);
            if(!dash_gauge_profile_bundle_apply(b[2],&cfg,b+37,b+59,b+84))return BLE_ATT_ERR_UNLIKELY;
            settings_changed();ui_dirty=true;return 0;
        }
        case PREF_LAYOUT_BRIDGE:return layout_access(conn,attr,ctxt,arg);
        case PREF_FILL_BRIDGE:return fill_access(conn,attr,ctxt,arg);
        default:break;
        }
        if(b[1]!=session.kind || b[2]!=session.index || !dash_prefs_unpack(b,n))return BLE_ATT_ERR_UNLIKELY;
        settings_changed();ui_dirty=true;return 0;
    }
    return BLE_ATT_ERR_UNLIKELY;
}
/* A complete gauge edit in one ATT write, validated before touching the live model. */
#define BUNDLE_LEN (PACKET_LEN+22+25+25)
static int bundle_access(uint16_t conn,uint16_t attr,struct ble_gatt_access_ctxt *ctxt,void *arg) {
    (void)conn;(void)attr;(void)arg;
    uint8_t b[BUNDLE_LEN];gauge_config_t cfg;
    if(ctxt->op!=BLE_GATT_ACCESS_OP_WRITE_CHR || OS_MBUF_PKTLEN(ctxt->om)!=sizeof(b) ||
       ble_hs_mbuf_to_flat(ctxt->om,b,sizeof(b),NULL)!=0) return BLE_ATT_ERR_INVALID_ATTR_VALUE_LEN;
    if(!valid(b))return BLE_ATT_ERR_UNLIKELY;
    decode_base(b,&cfg);
    if(!dash_gauge_bundle_apply(b[1],&cfg,b+34,b+56,b+81))return BLE_ATT_ERR_UNLIKELY;
    settings_changed();ui_dirty=true;return 0;
}
static int password_access(uint16_t conn,uint16_t attr,struct ble_gatt_access_ctxt *ctxt,void *arg) {
    (void)conn;(void)attr;(void)arg;
    char password[OTA_PASSWORD_MAX+1];
    if(ctxt->op==BLE_GATT_ACCESS_OP_READ_CHR){
        if(!ota_password_get(password)) return BLE_ATT_ERR_UNLIKELY;
        return os_mbuf_append(ctxt->om,password,strlen(password))==0?0:BLE_ATT_ERR_INSUFFICIENT_RES;
    }
    if(ctxt->op==BLE_GATT_ACCESS_OP_WRITE_CHR){
        unsigned n=OS_MBUF_PKTLEN(ctxt->om);
        if(n>OTA_PASSWORD_MAX || ble_hs_mbuf_to_flat(ctxt->om,password,sizeof(password),NULL)!=0 ||
           !ota_password_set((const uint8_t*)password,n))return BLE_ATT_ERR_INVALID_ATTR_VALUE_LEN;
        settings_changed();return 0;
    }
    return BLE_ATT_ERR_UNLIKELY;
}
static int save_access(uint16_t conn,uint16_t attr,struct ble_gatt_access_ctxt *ctxt,void *arg) {
    (void)conn;(void)attr;(void)arg;
    if(ctxt->op!=BLE_GATT_ACCESS_OP_READ_CHR)return BLE_ATT_ERR_UNLIKELY;
    uint8_t status=settings_status();
    return os_mbuf_append(ctxt->om,&status,1)==0?0:BLE_ATT_ERR_INSUFFICIENT_RES;
}
/* Defense in depth: GATT flags request pairing; handlers also reject an
 * unauthenticated connection and prevent operations during the OTA handoff. */
typedef int (*access_fn)(uint16_t,uint16_t,struct ble_gatt_access_ctxt*,void*);
static int guarded(access_fn fn,uint16_t conn,uint16_t attr,struct ble_gatt_access_ctxt *ctxt,void *arg) {
    atomic_fetch_add(&accesses,1);
    struct ble_gap_conn_desc desc;
    int rc=BLE_ATT_ERR_INSUFFICIENT_AUTHEN;
    if(ble_gap_conn_find(conn,&desc)==0 &&
       ble_session_allowed(&session,conn,desc.sec_state.encrypted,desc.sec_state.authenticated,atomic_load(&paused)))
        rc=fn(conn,attr,ctxt,arg);
    atomic_fetch_sub(&accesses,1);
    return rc;
}
#define WRAP(name) static int name##_guard(uint16_t c,uint16_t a,struct ble_gatt_access_ctxt *x,void *p){return guarded(name##_access,c,a,x,p);}
WRAP(slot)
WRAP(data)
WRAP(custom)
WRAP(engine)
WRAP(fonts)
WRAP(prefs)
WRAP(bundle)
WRAP(password)
WRAP(save)
WRAP(layout)
WRAP(fill)
WRAP(snapshot)
#define SEC_READ (BLE_GATT_CHR_F_READ|BLE_GATT_CHR_F_READ_ENC|BLE_GATT_CHR_F_READ_AUTHEN)
#define SEC_WRITE (BLE_GATT_CHR_F_WRITE|BLE_GATT_CHR_F_WRITE_ENC|BLE_GATT_CHR_F_WRITE_AUTHEN)
static const struct ble_gatt_svc_def services[]={
    {.type=BLE_GATT_SVC_TYPE_PRIMARY,.uuid=&svc_uuid.u,.characteristics=(struct ble_gatt_chr_def[]){
        {.uuid=&slot_uuid.u,.access_cb=slot_guard,.flags=SEC_READ|SEC_WRITE},
        {.uuid=&data_uuid.u,.access_cb=data_guard,.flags=SEC_READ|SEC_WRITE},
        {.uuid=&custom_uuid.u,.access_cb=custom_guard,.flags=SEC_READ|SEC_WRITE},
        {.uuid=&engine_uuid.u,.access_cb=engine_guard,.flags=SEC_READ|SEC_WRITE},
        {.uuid=&fonts_uuid.u,.access_cb=fonts_guard,.flags=SEC_READ|SEC_WRITE},
        {.uuid=&prefs_uuid.u,.access_cb=prefs_guard,.flags=SEC_READ|SEC_WRITE},
        {.uuid=&bundle_uuid.u,.access_cb=bundle_guard,.flags=SEC_WRITE},
        {.uuid=&password_uuid.u,.access_cb=password_guard,.flags=SEC_READ|SEC_WRITE},
        {.uuid=&save_uuid.u,.access_cb=save_guard,.flags=SEC_READ},
        {.uuid=&layout_uuid.u,.access_cb=layout_guard,.flags=SEC_READ|SEC_WRITE},
        {.uuid=&fill_uuid.u,.access_cb=fill_guard,.flags=SEC_READ|SEC_WRITE},
        {.uuid=&snapshot_uuid.u,.access_cb=snapshot_guard,.flags=SEC_READ|SEC_WRITE},
        {0}
    }}, {0}
};
static void advertise(void);
static int gap_event(struct ble_gap_event *event,void *arg)
{
    (void)arg;
    switch(event->type){
    case BLE_GAP_EVENT_CONNECT:
        if(event->connect.status!=0){advertise();break;}
        if(!ble_session_connect(&session,event->connect.conn_handle) || atomic_load(&paused)){
            ble_gap_terminate(event->connect.conn_handle,BLE_ERR_REM_USER_CONN_TERM);
            break;
        }
        /* Freeze all fresh CAN values at link establishment, before pairing or GATT reads. */
        {
            ecu_data_t data;
            ecu_data_snapshot(&data,(uint32_t)(esp_timer_get_time()/1000));
            dash_preview_capture(&connection_preview,&data);
            preview_block=0;
        }
        /* On page 4, request security explicitly rather than relying solely on
           a browser GATT read/write to trigger Android's pairing UI. On gauge
           pages, protected GATT accesses still allow a stored bond to encrypt. */
        if(ble_session_pairing_allowed(&session,event->connect.conn_handle,
                                       atomic_load(&pairing_allowed),atomic_load(&paused))){
            int rc=ble_gap_security_initiate(event->connect.conn_handle);
            if(rc && rc!=BLE_HS_EALREADY) ESP_LOGW(TAG,"BLE security request: %d",rc);
        }
        break;
    case BLE_GAP_EVENT_DISCONNECT:
        if(session.connected && session.conn==event->disconnect.conn.conn_handle){
            ble_session_reset(&session);atomic_store(&pairing_code,0);
            preview_block=0;dash_preview_capture(&connection_preview,NULL);
        }
        advertise();break;
    case BLE_GAP_EVENT_ADV_COMPLETE: advertise();break;
    case BLE_GAP_EVENT_REPEAT_PAIRING: {
        /* A phone that lost its keys may request a new pairing. Never delete a
           trusted bond just because a peer asks to pair on a gauge page. */
        if(!ble_session_replace_bond_allowed(&session,event->repeat_pairing.conn_handle,
                atomic_load(&pairing_allowed),atomic_load(&paused),
                event->repeat_pairing.new_authenticated,event->repeat_pairing.new_sc,
                event->repeat_pairing.new_bonding,event->repeat_pairing.new_key_size))
            return BLE_GAP_REPEAT_PAIRING_IGNORE;
        struct ble_gap_conn_desc desc;
        if(ble_gap_conn_find(event->repeat_pairing.conn_handle,&desc)!=0)
            return BLE_GAP_REPEAT_PAIRING_IGNORE;
        int rc=ble_store_util_delete_peer(&desc.peer_id_addr);
        if(rc!=0){
            ESP_LOGW(TAG,"Could not replace stale BLE bond: %d",rc);
            return BLE_GAP_REPEAT_PAIRING_IGNORE;
        }
        /* NimBLE retries pairing; the same displayed passkey gate still applies. */
        return BLE_GAP_REPEAT_PAIRING_RETRY;
    }
    case BLE_GAP_EVENT_PASSKEY_ACTION:
        if(event->passkey.params.action==BLE_SM_IOACT_DISP &&
           ble_session_pairing_allowed(&session,event->passkey.conn_handle,
                                      atomic_load(&pairing_allowed),atomic_load(&paused))){
            struct ble_sm_io io={0};io.action=BLE_SM_IOACT_DISP;
            io.passkey=100000U+esp_random()%900000U;
            atomic_store(&pairing_code,io.passkey);
            if(ble_sm_inject_io(session.conn,&io)==0) break;
        }
        atomic_store(&pairing_code,0);
        ble_gap_terminate(event->passkey.conn_handle,BLE_ERR_REM_USER_CONN_TERM);
        break;
    case BLE_GAP_EVENT_ENC_CHANGE:
        atomic_store(&pairing_code,0);
        if(event->enc_change.status!=0){
            ESP_LOGW(TAG,"BLE encryption/authentication failed: %d",event->enc_change.status);
            ble_gap_terminate(event->enc_change.conn_handle,BLE_ERR_REM_USER_CONN_TERM);
        }
        break;
    default:break;
    }
    return 0;
}
static void advertise(void)
{
    if(session.connected) return;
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
    if(rc==0){
        /* Existing subscribed bonded clients are notified before advertising.
           First-generation cached peers may not have discovered service 1801;
           the preference bridge handles those peers without bond deletion. */
        ble_svc_gatt_changed(1,UINT16_MAX);
        advertise();
    }else ESP_LOGE(TAG,"BLE address failed: %d",rc);
}
static void host_task(void *arg) { (void)arg; nimble_port_run(); nimble_port_freertos_deinit(); }
void ble_config_start(void)
{
    int rc=nimble_port_init();
    if(rc!=0){ESP_LOGE(TAG,"NimBLE init failed: %d",rc);return;}
    ota_credentials_init();
    ble_hs_cfg.sync_cb=on_sync;
    ble_hs_cfg.sm_io_cap=BLE_HS_IO_DISPLAY_ONLY;
    ble_hs_cfg.sm_mitm=1;
    ble_hs_cfg.sm_sc=1;
    /* Persist authenticated LE keys, not a MAC-address allowlist. */
    ble_hs_cfg.sm_bonding=1;
    ble_hs_cfg.sm_our_key_dist=BLE_SM_PAIR_KEY_DIST_ENC|BLE_SM_PAIR_KEY_DIST_ID;
    ble_hs_cfg.sm_their_key_dist=BLE_SM_PAIR_KEY_DIST_ENC|BLE_SM_PAIR_KEY_DIST_ID;
    ble_hs_cfg.store_status_cb=ble_store_util_status_rr;
    ble_store_config_init();
    rc=ble_gatts_count_cfg(services);if(rc==0) rc=ble_gatts_add_svcs(services);
    if(rc){ESP_LOGE(TAG,"GATT init failed: %d",rc);return;}
    /* Append the standard GATT service AFTER the established custom service. */
    ble_svc_gatt_init();
    nimble_port_freertos_init(host_task);
}

bool ble_config_take_update(void) { return atomic_exchange(&ui_dirty,false); }

uint32_t ble_config_pairing_code(void){return atomic_load(&pairing_code);}
void ble_config_allow_pairing(bool allow){atomic_store(&pairing_allowed,allow);if(!allow)atomic_store(&pairing_code,0);}
void ble_config_pause(bool pause){atomic_store(&paused,pause);if(pause)atomic_store(&pairing_code,0);}
bool ble_config_idle(void){return atomic_load(&accesses)==0;}
