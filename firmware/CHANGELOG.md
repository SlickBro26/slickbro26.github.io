# MicroSquirt AMOLED dash — major.minor release history

The old sequential package numbers are retained as aliases, so older downloads
remain identifiable. A major increment marks a substantially new capability;
minor increments count released adjustments within that capability. Start
each major version at .0. Separate build attempts and duplicate ZIP uploads
are not additional releases.

| Version | Old package / label | Change |
| --- | --- | --- |
| 1.0 | initial espidf | Four-page Waveshare dashboard |
| 1.1 | espidf_ui_update | Gauge layout, page indication and styling tweaks |
| 1.2 | espidf_responsive | Refresh and swipe responsiveness |
| 1.3 | halfmoon_layout | Mirrored half-moon arc layout |
| 2.0 | configurable_v2 | Gauge channel, color and thresholds configuration |
| 2.1 | configurable_v3_fix | Arc positioning and configuration controls |
| 2.2 | configurable_v4 | Independent low/high warning and danger colors and ranges |
| 3.0 | ble_v5 | Bluetooth phone configuration |
| 3.1 | ble_v5_equal_arcs | Matched arc diameters |
| 4.0 | wifi_ota_v6 | Wi-Fi firmware updates |
| 4.1 | ota_on_demand_v7 | Enable OTA only when requested |
| 4.2 | v8_splash_swipe | Startup splash, swipe-safe remote I/O buttons |
| 4.3 | v9_splash_fix | Splash sizing/startup recovery changes |
| 4.4 | v10_instant_pages | Instant page switching |
| 5.0 | v11_can | Initial read-only MicroSquirt dash broadcasts |
| 5.1 | v12_perimeter_arcs | Perimeter arcs and CAN status |
| 5.2 | v13 | No CAN status on configuration page |
| 5.3 | v14_units | Per-slot temperature and pressure units |
| 6.0 | v15_realtime_can | Realtime CAN groups, custom field mappings, duty calculation |
| 6.1 | would have been V16 | Independent page font sizes and explicit version metadata |
| 6.2 | — | Arc fill, gauge smoothing/precision/names/units, day/night brightness, conditional alarms, RGB palette and organized BLE menu |
| 6.3 | — | Dark panel initialization; reveal splash only after render; retry failed settings saves; authenticated BLE and persistent trusted-phone bonding; secure device-specific OTA, reliability checks, pinned dependencies and regression documentation |

Firmware project version comes from version.txt using ESP-IDF's project version
mechanism. Update the file, changelog and package filename together for each
future release; the boot log prints the embedded application version.


### V6.3 RC2 development (test build, not released)
- Single main-task settings writer, custom CAN / injector save retry and flash save acknowledgment.
- Authenticated Bluetooth pairing with on-screen passcode, session-scoped selectors, full grouped gauge edits and device-specific OTA password.
- OTA preflight and blanking checks, bounded uploads, idle exit, main-task reboot and pending-image rejection on UI startup failure.
- Field-wise runtime comparisons, lockfile from successful V6.3 build, regression tests. Development candidates remain Actions artifacts; final release only after approval.


### V6.3 RC3 — accepted stable release candidate
- Remember up to three authenticated BLE peers in NVS; subsequent encrypted/authenticated reconnections do not require a new passkey.
- New pairing and controlled stale-bond replacement still require page 4, Secure Connections and the displayed passkey; explicitly request security on page-4 connection.
- Retain existing single-client and OTA restrictions, GATT protocol, gauge settings and version. Add bond-policy and source regressions plus Android hardware acceptance tests.


### V6.3 stable — 2026-12-30
- Owner reported all delivered RC3 hardware acceptance checks passed and approved stable publication.
- Published artifact from [build 52881046374](https://github.com/SlickBro26/slickbro26.github.io/actions/runs/52881046374), exact source commit `0402bb55b07ffd3d055561638f926aedb4f2450c`, 2,394,096 bytes; SHA-256 `e9a4b91bf6f8f4d4114ea2a14c3e4cdf6ed6ed4c9545ed0e8986933e8d9496c2`. No new target build, no code or web changes after acceptance.
- Release: [v6.3](https://github.com/SlickBro26/slickbro26.github.io/releases/tag/v6.3). Previous binaries remain available. See [hardware acceptance record](../docs/TESTING.md#v63-stable-acceptance--2026-12-30).
- V6.4 will focus on gauge layout refinement; V7.0 physical CAN expansion remains separate.


### V6.4 development — layout refinement
- Branched from the accepted V6.3 source and closeout documentation; firmware version metadata set to 6.4. Owner approved 1–6 gauge pages with retained hidden configuration. Implemented one-sweep and three-arc templates, preserved two/four geometry, 24 stable gauge IDs, live page configuration and per-page fonts in Bluetooth, and additive versioned NVS records. See [layout preview and design](../docs/V6.4_LAYOUTS.md). Host regression checks passed; no V6.4 target build, hardware approval, website publication or release authorized.

- Refined the three-gauge template to a shared outer circle (one upper half, two lower quarters, three uniform gaps), with all three sweeps filling left to right. Other templates and settings unchanged. Added source geometry regression and hardware check.
- Added per-position fill direction for all 24 gauge slots with independent NVS persistence; Bluetooth previews now use the selected template geometry and a single fresh-CAN snapshot captured at connection, never a fabricated reading. Existing wire records and layout defaults preserved. Direction and snapshot host regressions pass; graphical browser, target and hardware validation remain pending.

## V6.4-diagnostic.1 (experiment, not RC2 or stable release)
RC1 runtime preserved with V6.3-compatible diagnostic capture and reader; CI requires matching RTC mailbox ABI. No root cause fix yet.

## V6.4 RC2 development (historical)
- V6.4-diagnostic.1 reproduced startup crash with matching ELF, preserved rollback record and returned to V6.3 diagnostic. Decoded LoadProhibited in LVGL background-arc radius mask.
- Fix pinned LVGL circle-cache invalidation after allocation failure through generated source; retain dependency lock. Add 64 KiB PSRAM LVGL pool and synchronous first gauge refresh before OTA confirmation. Host fault-injection and startup contract tests pass; target and hardware checks pending.
- Preserve lightweight remote diagnostics and matching ELF/ABI verification in future normal builds. No gauge geometry, BLE interface, partition or release changes.

### V6.4-rc.3 development — display reliability
- RC2 target passed, but owner reported a white-screen reboot and later partial screen freeze while Bluetooth still responded; no new panic captured.
- On-demand two-template cache, deferred swipes, four active gauge runtime states, reduced redundant style writes, per-boot health counters and lock-independent authenticated memory diagnostics. Owner approved off-screen alarms suspended; saved settings unchanged.
- Explicit build identity and GATT cache compatibility bridge, append standard Service Changed; preserve existing UUIDs/records/bonds. Host tests and target build pass; owner reported all 18 delivered hardware checks passed on 2027-01-01 ([record](../docs/TESTING.md#v64-rc3-owner-hardware-acceptance--2027-01-01)).

### V6.4-rc.4 development — larger page fonts (not built)
- Small = previous Large, Default = previous Extra large; extend Large and Extra large again. Retain all existing font IDs, independent page settings and storage/wire format.
- Raise maximum nominal readouts to 34 px (bars), 48 px (dual/triple arcs), 64 px (single arc). Enlarge text areas, reserve space above four horizontal bars while preserving row pitch and bar shape, keep all arc geometry and RC3 lazy cache. Static 56/64 px Montserrat bitmaps in flash.
- Adjust RC4+ browser preview to actual page font levels and revised text geometry; preserve older firmware preview. Host font scale/geometry/glyph-resource regression tests and full suite pass. No target build, candidate freeze, website publication or release authorized yet.

### V6.4-rc.4 configuration closeout (development, not built/released)
- Channel profiles share units, precision, smoothing, ranges, color states and conditional alarms; independent names/units placement/fill direction remain at the gauge position. Sparse, versioned persistence with visible-first migration and retention of unused channels.
- Four main BLE tabs, System pages/security/diagnostics/backup, fixed or last-gauge-page startup, all-settings JSON backup/restore (no secrets), expanded memory/NVS/OTA-slot diagnostics.
- Added profile migration, storage retry, startup and mock-GATT backup round-trip tests. Full target build and owner hardware acceptance pending.
