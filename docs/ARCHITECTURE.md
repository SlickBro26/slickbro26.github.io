# Architecture — V6

## Runtime flow

MicroSquirt → external CAN transceiver → TWAI receive task → ecu_data decoder/cache → snapshot → gauge channel selection & unit conversion → filter and alarm runtime → LVGL readout.

Phone Web Bluetooth → NimBLE GATT callbacks → validated shared configuration → display refresh and deferred NVS storage. The UI can also edit existing base gauge settings. No application CAN transmit is implemented in V6.

| Module (firmware/main) | Responsibility |
| --- | --- |
| app_main.c | Initialize NVS/config, ECU cache, CAN, simulated I/O, BLE and display. Main loop (~100 ms) updates UI and saves pending preferences. Controls OTA entry and startup splash lifetime. |
| can_interface.c | TWAI normal mode, receive queue, 2-second diagnostics, recovery on bus-off and restart after stopped. |
| ecu_data.c / realtime_fields.inc | Simple and realtime decoding, timestamps, cached frames, custom mappings, snapshot/freshness and derived boost. |
| gauge_config.c | Stable 130 channel IDs and defaults, base settings, NVS migration, units and derived channel access. |
| dash_preferences.c | Shared RGB palette, names, per-slot precision/unit placement/smoothing, alarm gates and timing, brightness, NVS. This is the single alarm/color implementation used by the UI. |
| page_fonts.c | Four independent font presets (RC4 raises pixel targets; same IDs), legacy font packet, deferred NVS persistence. |
| dash_fonts_large.c | RC4 static 56/64 px Montserrat readout glyphs, flash-resident; generator offline only. |
| dash_layout.c | V6.4 validated page count/layout, stable slot mapping, extra-page font preferences and per-slot fill direction; versioned records and deferred saves. |
| custom_sensors.c | Save/load 12 custom CAN mappings and injection events. |
| dash_lvgl_memory.c | Add 64 KiB PSRAM to the existing 64 KiB LVGL builtin allocation pool before creating UI templates, under BSP lock. Fail startup without consuming DMA memory if unavailable. |
| dash_diag.c / dash_diag_record.c | Bounded retained panic metadata, flash breadcrumbs only while OTA pending, validated recovery report, stable 256-byte mailbox ABI. |
| dash_ui.c | Six reusable LVGL templates (four gauge layouts plus I/O and setup), fonts, instant swipes, gesture/tap cancellation, display rendering, setup editor, OTA request. |
| ble_config.c | NimBLE service and twelve protected GATT characteristics (V6.4), packet validation, RAM edits and connection-time CAN snapshot. |
| wifi_ota.c | On-demand AP, HTTP application upload, boot partition selection, reboot, rollback confirmation. |
| remote_io.c | Four local simulated AUX states only. |
| splash_image.c / splash.rgb565 | Embedded full-screen RGB565 splash. |

## Task ownership

The Waveshare BSP adapter owns LVGL timing/task; app_main takes BSP display lock before manipulating UI. CAN RX task uses a critical section for cache writes/snapshot. Base gauge, preference and font stores use separate critical sections for state copies; app_main writes their pending NVS snapshots outside those critical sections. BLE host callbacks update validated state; app_main also writes custom mappings/injector events. Do not move network or flash I/O into critical sections or LVGL callbacks. Cross-module multi-record edits are not transactional (see known issues).

## Startup and OTA
V6.3 patches a generated copy of BSP 3.0.2 at CMake configure time, leaving the upstream source intact. It changes the init brightness and display-on anchors to dark/off and fails on missing or duplicated anchors. UI creates the original splash under display lock, explicitly refreshes, applies saved brightness and reveals the panel. app_main times the splash for 1.5 s and retries transition if necessary. Owner reported cold boot and OTA startup checks passed on the accepted candidate.

On page 4, ENABLE OTA requests a main-task handoff; it saves settings, attempts display blanking/refresh suspension, starts the AP and stops normal UI updates until reboot. The existing bootloader rollback mechanism marks the application valid after startup. Do not change slot sizes or upload bootloader/merged images through OTA. Known lock/OTA failure paths need separate tests before restructuring.

## Persistence
Base gauge slots: dash_gauges/slots_v3 with slots_v2 and slots_v1 migration. Custom mapping and injection events: dash_gauges/can_custom_v1 and inj_events_v1. Advanced preferences: dash_prefs/prefs_v1. Page fonts: dash_ui/fonts_v1. Preserve serialized sizes and indices; use versioned migration for changes. V6.3 adds retry after transient font NVS failures.


## RC2 reliability changes

App main is the sole normal settings writer and OTA reboot owner; BLE callbacks validate and apply RAM changes, then expose flash commit status. Paired legacy gauge/preferences and CAN/injector records use temporary NVS recovery journals. A valid journal is replayed at boot and removed only after both legacy mirrors commit; one-record changes retain their existing storage path. The gauge bundle and render snapshot use the same lock order (preferences then gauge settings), without NVS or LVGL calls in the critical section. BLE selectors live in a single authenticated connection; pairing code is presented by the LVGL task's lock-protected UI update, never from the BLE stack. OTA preflight gates writes, requires successful persistence and a rendered blank frame before Wi-Fi starts, and polls a bounded OTA state machine from the main task. No new CAN transmit path, sensor channels or vehicle output functionality.


## RC3 Bluetooth reconnection

NimBLE manages persistent authenticated LE bonds using its own NVS records in the existing partition. It can remember three peers; the existing single-active-session restriction and protected GATT characteristics remain. A restored encrypted/authenticated link needs no passkey; new/replacement authentication remains page-4-only and blocked during OTA. On page 4 the firmware also requests security immediately after accepting a connection. Native bond storage (including selective stale-peer deletion on an authorized repeat-pairing event) runs in NimBLE's host context, never the LVGL task or application settings writer. No application NVS keys or packet formats are changed. Owner reported persistent bonds across power cycles and OTA in the RC3 acceptance checklist. Detailed NVS space/wear and full-store eviction measurements remain separate bench items.


## V6.4 layout development

See [configurable gauge pages](V6.4_LAYOUTS.md) for visual geometry, stable slot mapping, page navigation and migration. Existing V6.3 6-slot NVS blobs/journals and four-font record stay byte-for-byte compatible. Additional gauge records (IDs 6–23) are independent combined records; new page layout configuration is separate. New pairing is permitted only on the trailing Configuration page. The fixed Remote I/O and OTA behavior are unchanged; UI lock ownership, deferred settings saves and raw alarm evaluation are retained. Target compile and hardware memory/performance checks pending.

RC2 development synchronously refreshes the first gauge screen before OTA confirmation and builds a generated LVGL radius-mask cache fix from exact upstream anchors. The protected OTA report and matching symbol archive are permanent lightweight diagnostics. See [remote diagnostics](REMOTE_DIAGNOSTICS.md). Target and physical verification pending.

## RC3 UI lifecycle
The six template IDs remain stable, but only two LVGL screen roots can be resident (active plus one most recently used inactive template). At boot create only the current gauge template. Deferred main-task transition evicts an inactive template before allocating a different one, unregisters all font pointers and resets widget caches when rebuilt. No screen deletion or drawing in gesture callback; the callback queues navigation and waits for moving touch release. Same-template logical swipes reuse widgets and reset four active runtime states. Owner opted out of background gauge alarm/filter evaluation; all settings remain stored for 24 IDs. All LVGL operations and pool sampling stay inside BSP display-lock ownership. Ten-hertz gauge samples and periodic NVS saves remain; 20 ms navigation polling improves responsiveness, subject to hardware confirmation. BLE health queries read an independent bounded RAM snapshot, not the display lock. System heap stats are collected at query time. See [RC3 diagnostics](REMOTE_DIAGNOSTICS.md#v64-rc2-observations-and-rc3-design--2026-12-31).

### V6.4 shared configuration (RC4 development)
After old gauge/preferences and page layout initialization, `dash_profiles_init` sets up a single PSRAM channel profile table, migrates visible-first, and persists sparse channel records with schema marker before BLE/UI initialization. The existing preferences mux coordinates shared profile and per-position snapshot edits. The display never reads NVS during render; app_main performs deferred saves. Startup selection is a compact separate record with a main-task 10-second stable-page dwell. `dash_system_diag` samples NVS on the main task every two seconds, reads running partition image metadata once, and packs frozen heap low-water/flash status through authenticated BLE; it does not take the LVGL lock. See [configuration contract](V6.4_CONFIGURATION.md).
