#include "dash_diag_record.h"
#ifdef ESP_PLATFORM
#include "esp_attr.h"
#else
#define IRAM_ATTR
#endif

/* Fixed-size bounded FNV-1a integrity check, not an authentication mechanism. */
uint32_t IRAM_ATTR dash_diag_checksum(const volatile dash_diag_record_t *r) {
    const volatile unsigned char *bytes=(const volatile unsigned char *)r;
    uint32_t h=2166136261u;
    for(size_t i=0;i<offsetof(dash_diag_record_t,checksum);i++)h=(h^bytes[i])*16777619u;
    return h;
}
bool dash_diag_valid(const dash_diag_record_t *r) {
    return r && r->magic==DASH_DIAG_MAGIC && r->schema==DASH_DIAG_SCHEMA &&
        r->stage>=DASH_DIAG_NVS_READY && r->stage<=DASH_DIAG_READY &&
        r->pending<=1 && r->depth<=DASH_DIAG_FRAMES &&
        !(r->flags&~(DASH_DIAG_PANIC|DASH_DIAG_TRUNCATED|DASH_DIAG_CORRUPT)) &&
        r->checksum==dash_diag_checksum(r);
}
void dash_diag_seal(dash_diag_record_t *r) {
    r->checksum=dash_diag_checksum(r);r->magic=DASH_DIAG_MAGIC;
}
bool dash_diag_same_image(const dash_diag_record_t *a,const dash_diag_record_t *b) {
    for(unsigned i=0;i<8;i++)if(a->elf_sha[i]!=b->elf_sha[i])return false;
    return true;
}
bool dash_diag_recover(const dash_diag_record_t *pending,const dash_diag_record_t *panic,
                       uint32_t reason,dash_diag_record_t *result) {
    bool p=dash_diag_valid(pending) && pending->pending;
    bool c=dash_diag_valid(panic) && (panic->flags&DASH_DIAG_PANIC);
    if(c && (!p || dash_diag_same_image(pending,panic))) *result=*panic;
    else if(p)*result=*pending;
    else return false;
    result->reset_reason=reason;dash_diag_seal(result);return true;
}
