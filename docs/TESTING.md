# Testing and release acceptance

## Non-negotiable regression policy

For every bug fix: capture the failure, add a test that would fail on the original version, fix it, demonstrate the test passes and keep it in the default host suite or relevant automated integration suite. For hardware-only issues add a repeatable hardware test with pass/fail criteria and automate the separable logic where feasible. Record original failure, reproduction conditions, new test name and actual result. Tests that have not run are pending, not passed.

## Host suite

Run from firmware: bash tests/run_host_tests.sh (C11 compiler, Node.js, Python 3 and CMake required). This is a local host test, not ESP32 target compilation. It includes:
- test_decode.c — legacy/realtime fields, custom mappings, signedness/byte order, stale data, invalid frames, wrap and injection events.
- test_units.c — slot unit conversion and limits.
- test_preferences.c — NVS migration, aliases, RGB, smoothing, precision, brightness, conditions, delay, grace, hysteresis, missing data and timer wrap.
- test_page_fonts.c — packet validation, defaults, independent sizes, persistence and retries after NVS open/set/commit failure.
- test_web.js — mocked DOM/GATT script, packets, palette, drafts, fonts and mapping.
- test_blank_boot.py — runs actual CMake patch on a synthetic BSP input; verifies dark commands and rejection of missing or duplicate anchors. It cannot prove panel output.
- test_web_browser.js — separate Playwright/Chromium mobile DOM + fake GATT test; run from firmware with Node + Playwright and installed Chromium (optional CHROMIUM_PATH). Not in default suite; real Bluetooth remains hardware-only.

V6.3 review: page-font retry test failed on unchanged original code and passed after fix; existing five host groups passed with the obsolete functions removed, and CMake patch fixture passed. Browser DOM/real Bluetooth and target compile are not claimed by this review.

## Hardware checklist — compare V6.2 with V6.3 RC

Park vehicle, maintain safe power, back up gauge configuration and ECU tune. Use the [V6.2 release](https://github.com/SlickBro26/slickbro26.github.io/releases/tag/v6.2) and approved V6.3 RC binary; record tag, checksum, commit, SDK, ECU settings, observed failures and serial logs. Never flash while driving.

| Test | Pass criterion |
| --- | --- |
| V6.2 baseline | Boot normally, verify all six gauges against known ECU values; record existing bugs before updating. |
| Cold boot (repeat at least 10 times) | No white flash or frozen splash; splash fills circle and transitions to page 1. |
| OTA reboot and night mode | Splash appears at stored brightness without full-brightness flash, UI resumes; rollback/recovery remains usable. |
| Swipe all four pages repeatedly | Instant transitions; no tearing, stuck screen or unexpected brightness change. |
| Page 3 swipe over AUX | Starting, crossing and releasing a swipe on buttons never changes simulated output; intentional taps toggle only one. |
| Double-tap pages 1 and 2 | Toggles day/night once; single tap, swipe and long press do not toggle; selected profile persists. |
| Font overlay on page 4 | Open/close, change every page size, verify text fits; swipes do not change pages while dialog is visible. Reboot and verify. |
| BLE config | Connect/reload/save across three tabs; gauge/alias names, unit placement, decimal zeros, RGB presets and font changes persist after reboot; old settings survive upgrade. |
| CAN | Compare representative channels with TunerStudio, including RPM, MAP, boost, AFR, temp and duty; disconnect/reconnect CAN; stale values show -- and recover. |
| Alarms | Simulated/bench sensor input crosses thresholds while smoothing is high; raw warning/danger, gating, delay, hysteresis and startup grace behave as configured. Do not deliberately provoke unsafe engine conditions. |
| OTA | With gauge parked and stable power, enable OTA, ensure display/refresh suspends, upload valid app binary; cancel/reboot path works. Check logs for DMA/lock issues. |
| Stability | Extended normal operation and repeated boot, monitor error logs, display locks and missed CAN frames. |

## Release gates
1. Review diff, tests, docs and compatibility. No full target build until owner approval.
2. Manually run ESP32-S3 firmware workflow for exact development commit. Check host suite, SDK build/link, warnings, image and size.
3. Publish vX.Y-rc.N from that successful artifact using manual release workflow. Record checksum. Do not rebuild simply to publish.
4. Owner performs physical tests and reports results; fix regressions with new tests; rebuild only after approval.
5. Merge accepted changes into main only with permission. Publish final tag from the exact tested build; release notes distinguish software and hardware checks. If merge alters code, retest relevant behavior. Do not overwrite a tag or a previous binary.
