# V6.3 closeout code review

Baseline: develop/v6.3 commit 26d48fddc4d19f52a28133bb676bb84757a3e7f6. Reviewed firmware module boundaries, CAN decode and mapping, gauge storage and alarm paths, font storage, BLE GATT, web configuration and mocked tests, OTA, startup patch, UI state and build/release setup. This is a targeted source review, not a complete formal safety/security audit or target compilation.

## Changes made
| Change | Reason / evidence |
| --- | --- |
| Remove gauge_palette declaration/definition | No call/reference outside original definition and header. RGB defaults and runtime lookup in dash_preferences.c are retained. Existing palette, migration and web tests cover the active implementation. |
| Remove gauge_alarm_color declaration/definition | No callers; dash_filter_and_alarm implements actual low/high conditions, color priorities and smoothing. Existing preference tests exercise warning/danger, raw measurement, OR/AND, stale input and timers. |
| Remove PI_F, unused C_RED initialization and unused threshold label pointer storage | No reads of these symbols; retain make_label call, label creation, font registration and coordinates. No UI layout change. Hardware checklist covers screens. |
| Replace deprecated hidden-flag query with lv_obj_is_hidden | Equivalent boolean query per LVGL API. Retains font-overlay swipe guard. Actual compilation and overlay testing pending. |
| Retry failed font NVS saves | Dirty flag was cleared before failed open/set/commit; now restored on failure, latest in-memory value retried. Added regression test that fails against original and passes after fix. No schema change. |
| Test blank-boot source patch | Exercise the actual CMake transformation against synthetic fixture, verify original source remains intact and missing/duplicate anchors fail closed. Hardware validation remains necessary. |
| Documentation and guardrails | Explicit project constraints, regression policy, test plan, contracts and known issues. |

No CAN transmit, gauge layout, BLE packet, web interface, NVS format, OTA partition or splash artwork changes. Retained historical channel placeholders and NVS migrations, historical documentation, separate custom-sensor save task, UI caches and fonts; apparent redundancy is not sufficient justification to remove compatibility/runtime behavior. Broader concurrency, security and OTA changes deferred, tracked in KNOWN_ISSUES.md. No target build, merge or release triggered.

## Validation scope
Host C and JavaScript tests run locally against source from V6.2 archive whose relevant blob hashes were matched to V6.3 branch. The CMake patch source was also hash-matched. New font regression failed before patch and passed afterward; existing decoder/unit/preference/JS tests and boot fixture passed. The current UI changes were reviewed by references and diff; full ESP-IDF linking/rendering and mobile DOM/BLE not tested. See TESTING.md for acceptance criteria. 
