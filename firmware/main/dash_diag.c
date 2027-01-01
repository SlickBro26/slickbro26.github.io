#include "dash_diag.h"
#include "dash_health.h"
#include "esp_attr.h"
#include "esp_app_desc.h"
#include "esp_ota_ops.h"
#include "esp_heap_caps.h"
#include "esp_system.h"
#include "esp_debug_helpers.h"
#include "esp_private/panic_internal.h"
#include "esp_memory_utils.h"
#include "xtensa_context.h"
#include "freertos/FreeRTOS.h"
#include "freertos/task.h"
#include "nvs.h"
#include "esp_log.h"
#include <stdio.h>
#include <string.h>
#include <inttypes.h>

/* Shared across the diagnostic recovery and instrumented test binaries.
   The build records and verifies this symbol's linked address and size.
   RTC_NOINIT is best effort across warm reset, never across lost power. */
RTC_NOINIT_ATTR volatile dash_diag_record_t dash_diag_rtc_mailbox;
static dash_diag_record_t current,last;
static volatile bool ready, panic_entered;
static bool last_valid, nvs_ok;

static bool read_record(nvs_handle_t h,const char *key,dash_diag_record_t *r) {
    size_t n=sizeof(*r);
    return nvs_get_blob(h,key,r,&n)==ESP_OK && n==sizeof(*r) && dash_diag_valid(r);
}
static bool store_record(nvs_handle_t h,const char *key,const dash_diag_record_t *r) {
    return nvs_set_blob(h,key,r,sizeof(*r))==ESP_OK && nvs_commit(h)==ESP_OK;
}
static void clear_pending(nvs_handle_t h) {
    esp_err_t e=nvs_erase_key(h,"pending_v1");
    if(e==ESP_OK && nvs_commit(h)!=ESP_OK)nvs_ok=false;
    else if(e!=ESP_OK && e!=ESP_ERR_NVS_NOT_FOUND)nvs_ok=false;
}
void dash_diag_init(void) {
    dash_diag_record_t panic,pending,recovered;
    memset(&pending,0,sizeof(pending));
    /* Copy only the mailbox, never arbitrary memory or task stack bytes. */
    const volatile unsigned char *src=(const volatile unsigned char *)&dash_diag_rtc_mailbox;
    unsigned char *dst=(unsigned char *)&panic;
    for(size_t i=0;i<sizeof(panic);i++)dst[i]=src[i];
    nvs_handle_t h;
    const bool opened=nvs_open("dash_diag",NVS_READWRITE,&h)==ESP_OK;
    nvs_ok=opened;
    if(opened) {
        last_valid=read_record(h,"last_v1",&last);
        if(!read_record(h,"pending_v1",&pending))memset(&pending,0,sizeof(pending));
    }
    if(dash_diag_recover(&pending,&panic,(uint32_t)esp_reset_reason(),&recovered)) {
        last=recovered;last_valid=true;
        if(nvs_ok && store_record(h,"last_v1",&last)) {
            clear_pending(h);
            dash_diag_rtc_mailbox.magic=0;
        } else nvs_ok=false; /* RAM report still available until another reset */
    } else dash_diag_rtc_mailbox.magic=0;
    if(opened)nvs_close(h);
    memset(&current,0,sizeof(current));
    current.schema=DASH_DIAG_SCHEMA;
    current.stage=DASH_DIAG_NVS_READY;
    current.reset_reason=(uint32_t)esp_reset_reason();
    memcpy(current.elf_sha,esp_app_get_description()->app_elf_sha256,32);
    esp_ota_img_states_t state;
    const esp_partition_t *partition=esp_ota_get_running_partition();
    current.pending=partition && esp_ota_get_state_partition(partition,&state)==ESP_OK &&
        state==ESP_OTA_IMG_PENDING_VERIFY;
    ready=true;
    dash_diag_checkpoint(DASH_DIAG_NVS_READY,ESP_OK);
}
void dash_diag_checkpoint(uint32_t stage,esp_err_t error) {
    current.stage=stage;current.error=(uint32_t)error;
    current.heap_internal=(uint32_t)heap_caps_get_free_size(MALLOC_CAP_INTERNAL|MALLOC_CAP_8BIT);
    current.largest_dma=(uint32_t)heap_caps_get_largest_free_block(MALLOC_CAP_INTERNAL|MALLOC_CAP_DMA);
    current.stack_free=(uint32_t)uxTaskGetStackHighWaterMark(NULL);
    if(current.pending) {
        dash_diag_seal(&current);
        nvs_handle_t h;
        if(nvs_open("dash_diag",NVS_READWRITE,&h)==ESP_OK) {
            if(!store_record(h,"pending_v1",&current))nvs_ok=false;
            nvs_close(h);
        } else nvs_ok=false;
    }
}
void dash_diag_finish(void) {
    /* Only invoked AFTER the existing OTA health confirmation. */
    if(current.pending) {
        nvs_handle_t h;
        if(nvs_open("dash_diag",NVS_READWRITE,&h)==ESP_OK){
            clear_pending(h);nvs_close(h);
        }else nvs_ok=false;
    }
    current.pending=0;dash_diag_checkpoint(DASH_DIAG_READY,ESP_OK);
}

/* Linker wrap of the SDK's port-to-system panic call. Follow the same bounded
   Xtensa frame-walking API as the native panic printer. Never allocate, log,
   write flash/NVS, take locks or restart in the hook. Native panic owns reboot. */
void __real_esp_panic_handler(panic_info_t *info);
void IRAM_ATTR __wrap_esp_panic_handler(panic_info_t *info) {
    if(ready && !panic_entered && info && info->frame && dash_diag_rtc_mailbox.magic!=DASH_DIAG_MAGIC) {
        panic_entered=true;
        volatile dash_diag_record_t *r=&dash_diag_rtc_mailbox;
        r->magic=0;
        const unsigned char *src=(const unsigned char *)&current;
        volatile unsigned char *dst=(volatile unsigned char *)r;
        for(size_t i=0;i<offsetof(dash_diag_record_t,checksum);i++)dst[i]=src[i];
        r->flags=DASH_DIAG_PANIC;
        r->core=(uint32_t)info->core;r->exception=(uint32_t)info->exception;
        const XtExcFrame *f=(const XtExcFrame *)info->frame;
        r->cause=f->exccause;r->fault_address=f->excvaddr;
        esp_backtrace_frame_t frame={.pc=f->pc,.sp=f->a1,.next_pc=f->a0,.exc_frame=f};
        r->depth=1;r->pc[0]=frame.pc;r->sp[0]=frame.sp;
        r->flags|=DASH_DIAG_TRUNCATED;
        r->checksum=dash_diag_checksum(r);r->magic=DASH_DIAG_MAGIC;
        while(frame.next_pc && r->depth<DASH_DIAG_FRAMES) {
            if(!esp_stack_ptr_is_sane(frame.sp)){r->magic=0;r->flags|=DASH_DIAG_CORRUPT;break;}
            uint32_t before=frame.sp;
            if(!esp_backtrace_get_next_frame(&frame) || frame.sp<=before){
                r->magic=0;r->flags|=DASH_DIAG_CORRUPT;break;
            }
            r->magic=0;
            unsigned i=r->depth;r->pc[i]=frame.pc;r->sp[i]=frame.sp;r->depth=i+1;
            r->checksum=dash_diag_checksum(r);r->magic=DASH_DIAG_MAGIC;
        }
        r->magic=0;
        if(!frame.next_pc)r->flags&=~DASH_DIAG_TRUNCATED;
        r->checksum=dash_diag_checksum(r);
        r->magic=DASH_DIAG_MAGIC;
    }
    __real_esp_panic_handler(info);
}

static const char *stage_name(uint32_t s) {
    switch(s){
    case DASH_DIAG_NVS_READY:return "NVS/gauge config ready";
    case DASH_DIAG_SETTINGS:return "load preferences";
    case DASH_DIAG_CAN:return "CAN initialization";
    case DASH_DIAG_BLE:return "BLE initialization";
    case DASH_DIAG_DISPLAY:return "display initialization";
    case DASH_DIAG_UI:return "UI templates/splash creation";
    case DASH_DIAG_SPLASH_EXIT:return "splash-to-gauge transition";
    case DASH_DIAG_CONFIRM:return "OTA image confirmation";
    case DASH_DIAG_READY:return "normal operation";
    default:return "unknown";
    }
}
esp_err_t dash_diag_report(dash_diag_emit_t emit,void *ctx) {
    char line[256],sha[65];
    esp_err_t e;
#define SEND(...) do {snprintf(line,sizeof(line),__VA_ARGS__);e=emit(ctx,line);if(e!=ESP_OK)return e;}while(0)
    SEND("M-Gauge diagnostic report v1\nRunning firmware: %s (diagnostic enabled)\nNVS diagnostic storage: %s\n",esp_app_get_description()->version,nvs_ok?"available":"error; report may be RAM-only");
    SEND("Current checkpoint: %s\nCurrent boot reset reason: %" PRIu32 "\n",stage_name(current.stage),current.reset_reason);
    e=dash_health_report(emit,ctx);if(e!=ESP_OK)return e;
    if(!last_valid){SEND("No recorded failed startup or panic is available.\n");return ESP_OK;}
    const unsigned char *id=(const unsigned char *)last.elf_sha;
    for(unsigned i=0;i<32;i++)snprintf(sha+2*i,3,"%02x",id[i]);
    SEND("\nHistorical recovered attempt ELF SHA-256: %s\n",sha);
    SEND("Last checkpoint (entered, not necessarily completed): %s\nError: 0x%08" PRIx32 "\nPending OTA: %" PRIu32 "\nRecovery reset reason: %" PRIu32 "\n",stage_name(last.stage),last.error,last.pending,last.reset_reason);
    SEND("Internal free heap: %" PRIu32 " bytes\nLargest internal DMA block: %" PRIu32 " bytes\nMain task minimum stack free: %" PRIu32 " bytes\n",last.heap_internal,last.largest_dma,last.stack_free);
    if(!(last.flags&DASH_DIAG_PANIC)){SEND("No panic backtrace captured; checkpoint-only recovery.\n");return ESP_OK;}
    SEND("Panic core: %" PRIu32 "\nException category: %" PRIu32 "\nXtensa cause: 0x%08" PRIx32 "\nFault address: 0x%08" PRIx32 "\nBacktrace (raw PC:SP pairs):\n",last.core,last.exception,last.cause,last.fault_address);
    for(unsigned i=0;i<last.depth;i++)SEND("0x%08" PRIx32 ":0x%08" PRIx32 "\n",last.pc[i],last.sp[i]);
    SEND("Trace flags: 0x%08" PRIx32 " (2=truncated, 4=corrupt frame)\nDecode using the exact candidate ELF. No raw stack contents or credentials included.\n",last.flags);
#undef SEND
    return ESP_OK;
}
