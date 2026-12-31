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
| 6.3 (development) | — | Dark panel initialization; reveal the existing splash only after its first render, using saved brightness; retry failed font saves; remove obsolete gauge code; document contracts and regression policy |

Firmware project version comes from version.txt using ESP-IDF's project version
mechanism. Update the file, changelog and package filename together for each
future release; the boot log prints the embedded application version.


### V6.3 RC2 development (test build, not released)
- Single main-task settings writer, custom CAN / injector save retry and flash save acknowledgment.
- Authenticated Bluetooth pairing with on-screen passcode, session-scoped selectors, full grouped gauge edits and device-specific OTA password.
- OTA preflight and blanking checks, bounded uploads, idle exit, main-task reboot and pending-image rejection on UI startup failure.
- Field-wise runtime comparisons, lockfile from successful V6.3 build, regression tests. Development candidates remain Actions artifacts; final release only after approval.


### V6.3 RC3 development (not built or released)
- Remember up to three authenticated BLE peers in NVS; subsequent encrypted/authenticated reconnections do not require a new passkey.
- New pairing and controlled stale-bond replacement still require page 4, Secure Connections and the displayed passkey; explicitly request security on page-4 connection.
- Retain existing single-client and OTA restrictions, GATT protocol, gauge settings and version. Add bond-policy and source regressions plus Android hardware acceptance tests.

## V6.3-diagnostic.1 (experimental, not a release)
Accepted V6.3 code plus bounded startup checkpoints, retained panic backtrace and password-protected OTA-page diagnostic download. Full crash dumps require a partition absent on installed hardware; no partition change. Preserve normal rollback and matching candidate ELF. See docs/REMOTE_DIAGNOSTICS.md.
