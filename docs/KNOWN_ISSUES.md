# Known issues and risk register

As of the V6.3 closeout review. A compiled baseline is not a hardware-tested baseline.

| Item | Status / next action |
| --- | --- |
| White flash before splash | V6.3 dark-start driver patch previously compiled. New host CMake fixture test verifies patch anchors; physical cold boot, OTA reboot and night profile must still be checked. A pre-firmware power-on flash may require hardware investigation. |
| Splash stuck / sporadic LVGL lock timeout | Prior fixes use BSP locking and main-task splash transition. Monitor repeated boots. A timeout is not automatically a harmless warning. |
| Tearing with swipe animation | Replaced animation with instant screen transfer in V4.4; preserve this. |
| AUX toggles during swipes | Movement cancellation in UI; validate starts on and passes over buttons. |
| Full-time Wi-Fi caused DMA allocation failure | On-demand OTA introduced V4.1. Preserve the suspension and verify actual blanking. |
| LVGL hidden flag deprecation | V6.3 review uses lv_obj_is_hidden instead of lv_obj_has_flag. Await target compile and font dialog hardware check. |
| Page-font setting lost after transient NVS error | Fixed in V6.3 review: restore dirty flag and retry. Regression test covers open/set/commit failure and latest edit wins. |
| Custom CAN/injector persistence failures | Existing BLE save task clears custom_dirty before a void save; a failed NVS write can be lost. Deferred to a separately tested persistence change, not silently restructured in this review. |
| OTA handoff | dash_ui_suspend_for_ota returns void even if lock acquisition fails, and pauses refresh immediately after loading blank. App may start Wi-Fi despite failed lock/unfinished flush. Review with target/bench tests before modifying. |
| OTA HTTP timeouts and reboot-task failures | Receive loop retries socket timeout without an overall deadline; task creation results not checked. Separate reliability/security work. |
| BLE security / OTA authentication | No GATT authentication and public default OTA password; OTA is on demand, not security by itself. Plan authenticated configuration and device-specific credentials before physical outputs. |
| BLE multi-record configuration | Non-atomic saves and shared selectors; assess disconnect/concurrent connection behavior. |
| Bytewise comparison of C structs | Gauge runtime uses memcmp including potential padding. Review for spurious filter resets if observed; do not alter persisted structs casually. |
| Unpinned transitive dependencies | BSP pinned, LVGL range retained; lockfile from verified artifact records resolved versions. Consider version-lock strategy separately. |
| V6.2 hardware acceptance | Owner has not yet tested it; preserve release as comparison baseline. |
| V6.3 RC | No new candidate built or published by the closeout review. Full target build and bench acceptance await approval. |

Do not infer fixes are complete because a warning disappeared or host test passed. For each issue fixed, retain its regression test and update this file. No new vehicle control or CAN expansion behavior is enabled.
