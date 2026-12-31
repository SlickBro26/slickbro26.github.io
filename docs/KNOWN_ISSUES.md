# Known issues and risk register

Updated 2026-12-29 with owner-reported RC1 hardware results; see [testing record](TESTING.md#owner-reported-rc1-hardware-validation--2026-12-29). A compiled baseline is not a hardware-tested baseline.

| Item | Status / next action |
| --- | --- |
| White flash before splash | Owner reports RC1 cold boot without white flash; fix worked perfectly and OTA reboot passed. Host CMake fixture verifies patch anchors. Exact tested binary attribution and specific night-profile boot conditions remain to be verified. Preserve regression checks. |
| Splash stuck / sporadic LVGL lock timeout | Owner reports repeated power cycles and extended operation without freezing in RC1. Prior fixes use BSP locking and main-task splash transition. Continue monitoring lock warnings; serial logs not supplied. |
| Tearing with swipe animation | Replaced animation with instant screen transfer in V4.4; RC1 owner reports instant page switching without tearing. Preserve this. |
| AUX toggles during swipes | Movement cancellation in UI; validate starts on and passes over buttons. |
| Full-time Wi-Fi caused DMA allocation failure | On-demand OTA introduced V4.1. Preserve the suspension and verify actual blanking. |
| LVGL hidden flag deprecation | V6.3 review uses lv_obj_is_hidden instead of lv_obj_has_flag. Await target compile and font dialog hardware check. |
| Page-font setting lost after transient NVS error | Fixed in V6.3 review: restore dirty flag and retry. Regression test covers open/set/commit failure and latest edit wins. |
| Custom CAN/injector persistence failures | RC2 fixes dirty-flag retry for open/set/commit failures and takes a coherent custom/injector snapshot. Single main-task writer; host failure injection passes. Target/bench pending. |
| OTA handoff | RC2 requires successful save and display lock, renders blank synchronously, sends zero brightness before pausing refresh, and starts Wi-Fi only after success. Actual panel DMA/locking still requires bench validation. |
| OTA HTTP timeouts and reboot-task failures | RC2 bounds inactivity and total upload duration, aborts interrupted images, reboots from main task without allocating a restart task, and returns to dash after ten minutes inactive; target/bench pending. |
| BLE security / OTA authentication | RC2 requires authenticated encrypted LE Secure Connections, passkey shown only while page 4 is open, and provisions a unique persisted OTA password configurable from the secure browser UI. No shared default in active code. Owner reports RC2 hardware testing complete except intermittent Android passkey prompt failure; RC3 uses authenticated persistent bonding, explicit page-4 security request and page-4-gated stale-bond replacement. New policy and source regression tests pass; target build, reconnect/power-cycle/OTA and actual bond storage verification pending. No flash encryption or signed firmware enforcement added; physical access remains trusted. |
| BLE multi-record configuration | RC2 scopes selectors to one active connection and validates a full grouped gauge edit before applying. Flash status is acknowledged; old clients can still partially write. RC2 uses temporary recovery journals for paired gauge/preferences and custom CAN/injector writes, preserving legacy NVS keys. Fault-injection replay passes; real NVS power-cut verification and space/wear measurement pending. Avoid power loss before save confirmation. |
| Bytewise comparison of C structs | RC2 replaces runtime struct memcmp with semantic field/string comparison; regression demonstrates false reset against old source and passes after fix. |
| Unpinned transitive dependencies | RC2 commits dependencies.lock from successful V6.3 Actions run 52440360928 (verified archive SHA-256). Build must fail if resolution rewrites it. First target compile pending. |
| V6.2 hardware acceptance | Owner reports comparing RC1 against v6.2 and retaining all settings during the upgrade. Preserve release as comparison baseline. |
| V6.3 RC | Owner reports 23/23 hardware checks passed for firmware identified as v6.3-rc.1. Exact artifact and source revision not yet confirmed; no corresponding GitHub release/tag located. Owner reports RC2 hardware testing complete with Bluetooth pairing as the only concern (2026-12-30); no per-test RC2 log or exact flashed checksum provided. RC3 bond fix pending approved target build and focused physical tests. |

Do not infer fixes are complete because a warning disappeared or host test passed. For each issue fixed, retain its regression test and update this file. No new vehicle control or CAN expansion behavior is enabled.
