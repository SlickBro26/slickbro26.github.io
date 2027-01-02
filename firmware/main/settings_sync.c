#include "settings_sync.h"
#include "gauge_config.h"
#include "dash_preferences.h"
#include "page_fonts.h"
#include "dash_layout.h"
#include "ota_credentials.h"
#include <stdatomic.h>

static atomic_uint revision, committed, failures;
unsigned settings_failure_count(void){return atomic_load(&failures);}
static atomic_bool failed;
void settings_changed(void) { atomic_fetch_add(&revision,1); }
uint8_t settings_status(void) {
    if(atomic_load(&failed)) return SETTINGS_RETRY;
    return atomic_load(&revision)==atomic_load(&committed)?SETTINGS_SAVED:SETTINGS_PENDING;
}
bool settings_save_pending(void) {
    unsigned cutoff=atomic_load(&revision);
    /* Try every record even if one fails. New edits during the save remain dirty. */
    bool config=dash_config_save_pending();
    bool fonts=page_fonts_save_pending();
    bool custom=ecu_custom_save_pending();
    bool credentials=ota_credentials_save_pending();
    bool layout=dash_layout_save_pending();
    bool fill=dash_fill_save_pending();
    bool startup=dash_startup_save_pending();
    bool ok=config && fonts && custom && credentials && layout && fill && startup;
    if(ok) atomic_store(&committed,cutoff);
    if(!ok)atomic_fetch_add(&failures,1);
    atomic_store(&failed,!ok);
    return ok && atomic_load(&revision)==cutoff;
}
