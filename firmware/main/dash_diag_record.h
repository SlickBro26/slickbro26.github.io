#pragma once
#include <stdbool.h>
#include <stdint.h>
#include <stddef.h>

#define DASH_DIAG_MAGIC 0x44494147u
#define DASH_DIAG_SCHEMA 1u
#define DASH_DIAG_FRAMES 20u
enum {
    DASH_DIAG_NVS_READY=1, DASH_DIAG_SETTINGS, DASH_DIAG_CAN, DASH_DIAG_BLE,
    DASH_DIAG_DISPLAY, DASH_DIAG_UI, DASH_DIAG_SPLASH_EXIT,
    DASH_DIAG_CONFIRM, DASH_DIAG_READY
};
enum { DASH_DIAG_PANIC=1u, DASH_DIAG_TRUNCATED=2u, DASH_DIAG_CORRUPT=4u };
/* All members have fixed 32-bit representation. No pointers or stack contents.
   Shared by the two independently linked images; change schema on ABI change. */
typedef struct {
    uint32_t schema, stage, error, pending, reset_reason;
    uint32_t heap_internal, largest_dma, stack_free;
    uint32_t flags, core, exception, cause, fault_address, depth;
    uint32_t elf_sha[8], pc[DASH_DIAG_FRAMES], sp[DASH_DIAG_FRAMES];
    uint32_t checksum, magic;
} dash_diag_record_t;
_Static_assert(sizeof(dash_diag_record_t)==256, "diagnostic ABI changed");
uint32_t dash_diag_checksum(const volatile dash_diag_record_t *record);
bool dash_diag_valid(const dash_diag_record_t *record);
void dash_diag_seal(dash_diag_record_t *record);
bool dash_diag_same_image(const dash_diag_record_t *a,const dash_diag_record_t *b);
/* A matching panic is more informative than a pending checkpoint. An unrelated
   stale mailbox must not replace the newer pending attempt. */
bool dash_diag_recover(const dash_diag_record_t *pending,const dash_diag_record_t *panic,
                       uint32_t reason,dash_diag_record_t *result);
