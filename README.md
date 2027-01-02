# MicroSquirt AMOLED Dash

A compact, configurable digital dashboard for MicroSquirt-powered vehicles, built for the round **Waveshare ESP32-S3-Touch-AMOLED-1.75-B** display. The goal is to replace a collection of separate aftermarket gauges with a single, easy-to-read instrument that can also serve as a future CAN I/O interface.

[Bluetooth configuration](https://slickbro26.github.io/) · [Firmware documentation](firmware/README.md) · [CAN setup](firmware/README_V15.md) · [Builds](https://github.com/SlickBro26/slickbro26.github.io/actions) · [Releases](https://github.com/SlickBro26/slickbro26.github.io/releases) · [Development history](firmware/CHANGELOG.md)

## Maintainer documentation

See [AGENTS.md](AGENTS.md) for permanent project rules and [engineering documentation](docs/README.md) for architecture, hardware, CAN/BLE contracts, known issues, testing and the V6.3 code review. Every bug fix requires regression coverage.

## Project status

| | Version | Status |
| --- | --- | --- |
| Stable release | **[V6.3](https://github.com/SlickBro26/slickbro26.github.io/releases/tag/v6.3)** | Stable; exact RC3 binary accepted by owner on hardware |
| [Development branch](https://github.com/SlickBro26/slickbro26.github.io/tree/v6.4) | **V6.4** | Configurable gauge pages, per-position fill direction and CAN snapshot preview implemented; RC1 target build passed; OTA startup failed; diagnostic stack identifies LVGL radius-mask rendering; RC2 target passed, swipe freeze reported with BLE still working; RC3 bounded on-demand screen cache and Bluetooth diagnostics passed all 18 owner hardware checks; RC4 larger fonts, shared channel profiles, startup page, backup/restore and System diagnostics staged for testing |
| [RC1 build](https://github.com/SlickBro26/slickbro26.github.io/actions/runs/52910388882) | **[V6.4-rc.1](https://github.com/SlickBro26/slickbro26.github.io/tree/v6.4-rc.1)** | Compiled and SHA-256 verified; owner reported OTA rollback to V6.3 ([failure record](docs/TESTING.md#v64-rc1-ota-startup-failure--2026-12-31)) |
| Next major revision | **V7.0** | Physical CAN I/O expansion planned |

The dashboard is currently a **read-only ECU telemetry display**. The remote I/O screen is a local simulation, not an active vehicle control interface.

## V6.4 closeout — in development

- Shared channel profiles: units, precision, smoothing, display range, five color states and conditional low/high alarms follow the channel across all pages, even when no gauge currently uses it. Channel names and optional gauge-position names retain their existing behavior; unit placement and fill direction remain independent of the shared profile.
- Bluetooth navigation: Gauges (Layout, Colors, Alarms), Display (Brightness, Fonts, Palette), Channels (Names, CAN sensors, Engine), System (Pages, Security & Backup, Diagnostics). Gauge positions and the gauge editor appear only after connecting; System tabs remain visible when disconnected or unsupported.
- System → Pages supports starting on a specific gauge page or the last gauge page viewed for at least ten seconds. Removed pages fall back to page 1.
- System → Security & Backup exports/imports portable configuration JSON, including all 130 channels and all 24 positions; it excludes credentials, bonds and live ECU readings. Restore validates the entire file first and reports unconfirmed or partial writes explicitly.
- Diagnostics adds per-heap low-water marks, NVS entry usage, running image/OTA capacity and failed settings-write attempts without locking the display.

RC4 remains a development candidate; the source and website changes require a separately approved target build, live site publication and hardware acceptance. See [configuration contracts](docs/V6.4_CONFIGURATION.md).

## Completed V6.3 — stable

V6.3 was released on December 30, 2026 from the exact owner-accepted RC3 application binary, not a new compilation. It is the recommended baseline for comparison and rollback.

- Eliminated the white boot flash by keeping the AMOLED dark until the existing splash is ready; cold boot, OTA reboot and saved brightness behavior passed owner checks.
- Preserved instant page switching, gauge functions, configuration and Wi-Fi OTA. Hardened the OTA handoff, upload timeouts, image abort/recovery and device-specific Wi-Fi credentials.
- Authenticated, encrypted Bluetooth configuration with persistent phone bonding and page-gated first/replacement pairing. RC3 resolved the intermittent passkey-prompt concern in the delivered owner checklist.
- Grouped gauge edits, flash-save acknowledgement, and recovery/retry handling for settings, fonts and custom CAN mappings.
- Pinned ESP-IDF v6.1 component dependencies; introduced maintainer instructions, engineering docs, regression tests, manual builds and release-from-verified-artifact workflow.

See the [V6.3 stable acceptance record](docs/TESTING.md#v63-stable-acceptance--2026-12-30) for the build, binary checksum, owner-reported checks and remaining bench-only verification.

## Dashboard layout

The 466 × 466 pixel AMOLED is deliberately kept uncluttered. V6.3 swipes between four pages with instant page changes. V6.4 development preserves this default but supports 1–6 configurable gauge pages (1–4 gauges per page), followed by the fixed Remote I/O and Configuration pages. See the [V6.4 layout preview and design](docs/V6.4_LAYOUTS.md).

| Default page (V6.3 and V6.4 upgrade) | Layout and purpose |
| --- | --- |
| **1 — Arc gauges** | Two mirrored half-moon gauges with large values, labels and units. Both arcs fill from left to right. |
| **2 — Bar gauges** | Four horizontal bar gauges with numeric readouts. |
| **3 — Remote I/O** | Touch controls for simulated outputs; swipe-safe interaction. Reserved for future CAN expansion. |
| **4 — Configuration** | On-device gauge/channel selection, ranges, threshold and color settings, page fonts and on-demand OTA. Advanced configuration is handled on the phone. |

### V6.4 development layouts

Configure the number of gauge pages and each page's layout under **Bluetooth → Display → Pages** using the matching V6.4 frontend. Remote I/O and Configuration always follow the gauge pages, regardless of count. Gauge position IDs remain stable; hidden settings are retained when changing layouts or page count.

| Gauges per page | Geometry |
| --- | --- |
| 1 | Large 250° perimeter arc |
| 2 | Existing equal-diameter mirrored half-moon arcs |
| 3 | One upper arc and two lower quarter-arcs on the same perimeter, separated at 3, 6 and 9 o'clock |
| 4 | Existing horizontal bar gauges |

See the [layout geometry and illustrations](docs/V6.4_LAYOUTS.md) for details.

Each of the 24 positions has an independently saved left-to-right or right-to-left fill direction. The matching Bluetooth editor previews the selected gauge's real geometry, configured range, fill direction, units, precision and name. It uses a freshness-checked snapshot of all 130 native channel readings at Bluetooth connection, including derived and custom fields. Missing or stale readings show `--`; reconnect to capture again. This is neither a telemetry stream nor a datalogger. The preview uses raw readings and the normal color, not a simulation of live smoothing or alarms.

## Features

### ECU telemetry

- Receives MicroSquirt MS2/Extra CAN dash broadcasts and extended realtime data broadcasts (configured via TunerStudio).
- 130 selectable channel options, including supported broadcast fields, derived values, custom channels and historical placeholders. Availability depends on the ECU firmware, enabled packets, sensor wiring and the tune.
- RPM, MAP/boost, coolant and intake temperature, TPS, AFR and target AFR, ignition advance, pulse width, calculated injector duty, battery voltage, fuel corrections, dwell and other supported parameters.
- 12 configurable custom CAN sensor mappings for oil pressure, oil temperature, fuel pressure, methanol pressure, ADC readings and general-purpose fields. Set the CAN ID, offset, data width, signedness, byte order and linear calibration.
- Live CAN status and per-channel freshness checks; missing or stale measurements display `--` instead of fabricated values.
- Receive-only application traffic in the current firmware. The CAN controller participates in normal bus acknowledgement; the dash does not send tune changes or vehicle output commands.

### Gauge customization

- Independently assign any supported channel to each of the six V6.3 gauge positions (up to 24 in V6.4 development).
- Set minimum/maximum range and separate low/high warning and danger thresholds.
- Five color states per gauge: normal, low warning, low danger, high warning and high danger.
- Shared, editable RGB palette with eight original colors and up to 16 total presets.
- Gauge smoothing with 0–95% damping; alarm evaluation remains independent of display smoothing.
- Automatic or manual decimal precision (0–3 places) with trailing zeros retained.
- Per-gauge names, global channel aliases, and selectable unit placement (original, hidden, below or beside the value).
- Independent Celsius/Fahrenheit and kPa/PSI preferences for applicable gauges.
- Conditional visual alarms with up to two channel conditions per side, AND/OR logic, trigger delay, startup grace and hysteresis.
- Independent font size on each page; adjustable day and night brightness profiles, with double-tap switching on the gauge pages.
- Configuration persists in non-volatile storage.

### Bluetooth configuration

Configure the dash from an Android phone using a Web Bluetooth-compatible browser such as Chrome. No native Android app is required, and the phone can remain connected to its normal Wi-Fi network.

Open **[slickbro26.github.io](https://slickbro26.github.io/)**, connect to the MicroSquirt Dash, and edit gauge layout, colors, alarms, display settings, channel names, custom mappings or injector duty calculation. Save the changes to the device.

Only the current Bluetooth configuration interface is published. Older interfaces are deprecated and retained in their original Git branches, tags and commit history for archival purposes; do not publish version-specific copies. The owner-approved V6.4-rc.3 frontend replaces RC1 at the canonical URL for hardware testing; explicit build identity, cached GATT compatibility, and live Bluetooth diagnostics are included. Optional characteristic discovery retains V6.3 configuration, authentication and OTA password controls; the new layout, fill direction and snapshot features require V6.4 firmware. Older firmware without a CAN snapshot shows `--` in the preview. Website publication does not release V6.4 firmware. New phones pair on the Configuration page once; trusted phones can reconnect without a passkey.

### Firmware updates

Wi-Fi OTA is enabled only when requested from the Configuration page (page 4 in V6.3 and the default V6.4 layout; always the final page in V6.4). Open Configuration to pair a new phone, then read/change the unique OTA password under System → Security & Backup in the Bluetooth webpage before entering OTA. Wait for Saved to flash. The display refresh is suspended to preserve memory during the update; normal operation resumes after rebooting. No need to repeatedly remove the gauge from the truck for USB flashing.

For a device with the existing OTA partition layout, download the standalone application binary from [GitHub Releases](https://github.com/SlickBro26/slickbro26.github.io/releases) or a successful development build, enable OTA while parked, connect to the dashboard's OTA Wi-Fi network, and open `http://192.168.4.1`. Upload the application `.bin`, not the ZIP, bootloader or merged image.

## Hardware and firmware

| Component | Specification |
| --- | --- |
| Display | Waveshare ESP32-S3-Touch-AMOLED-1.75-B, round capacitive touchscreen |
| Resolution | 466 × 466 pixels |
| MCU | ESP32-S3 |
| ECU / test target | MicroSquirt MS2/Extra 3.4.4 |
| CAN | ESP32 TWAI with an external CAN transceiver (SN65HVD230 module); 500 kbit/s |
| SDK | ESP-IDF v6.1 |
| Graphics | LVGL 9 with Waveshare board support |
| Configuration | Bluetooth LE and a GitHub Pages Web Bluetooth frontend |
| Flash layout | 16 MB flash; two 6 MiB OTA application slots |

See the [CAN setup documentation](firmware/README_V15.md) for broadcast groups, channel mappings, custom sensor calibration and injector duty calculation. Not every value or custom expression visible in TunerStudio is automatically available over CAN.

## Development timeline

The project uses a major.minor version system. Major increments mark new capabilities; minor increments mark improvements within that generation. Commits and test builds do not increment the version automatically.

| Version | Development milestone |
| --- | --- |
| V1.0 | Initial four-page ESP-IDF dashboard |
| V1.1 | Gauge styling and page layout refinements |
| V1.2 | Touch and refresh responsiveness |
| V1.3 | Mirrored half-moon gauge layout |
| V2.0 | Configurable gauge channels, colors and thresholds |
| V2.1 | Gauge positioning and configuration control fixes |
| V2.2 | Separate low/high warning and danger colors and ranges |
| V3.0 | Bluetooth configuration through an Android browser |
| V3.1 | Equal-diameter mirrored arcs |
| V4.0 | Wi-Fi over-the-air firmware updates |
| V4.1 | On-demand OTA with memory-saving display suspension |
| V4.2 | Startup splash artwork and swipe-safe remote I/O controls |
| V4.3 | Splash sizing and startup recovery fixes |
| V4.4 | Instant page switching instead of swipe animations |
| V5.0 | Initial MicroSquirt CAN dash broadcasting |
| V5.1 | Perimeter arc layout and live CAN status |
| V5.2 | Cleaner configuration page without CAN footer |
| V5.3 | Per-gauge temperature and pressure unit conversions |
| V6.0 | Expanded realtime CAN decoding, custom sensor mapping and injector duty |
| V6.1 | Individual page font configuration and version metadata |
| **V6.2** | Gauge smoothing, precision, naming, unit placement, brightness profiles, conditional alarms, RGB colors and reorganized Bluetooth UI |
| **V6.3** | Stable (owner accepted): dark splash startup, configuration and OTA reliability, authenticated Bluetooth with persistent phone bonding, pinned dependencies and regression coverage |
| **V6.4 — development** | Configurable 1–6 gauge pages, four layouts, 24 stable position IDs, per-gauge fill direction, true-geometry previews with connection-time CAN readings; RC1 target build passed, OTA startup failed; remote diagnostic reproduction succeeded, RC2 target passed but hardware freeze reported; RC3 cache/diagnostics changes passed hardware checklist; RC4 increases all font presets |

The [full changelog](firmware/CHANGELOG.md) also records the original sequential package names so earlier project downloads remain identifiable.

## Roadmap

### V6.3 — Housekeeping and reliability

- [x] Establish a verified ESP-IDF v6.1 compilation and regression-test workflow.
- [x] Use manual-only firmware builds so changes can be batched into a test revision.
- [x] Implement and compile the dark-start splash sequence.
- [x] Owner hardware acceptance: RC1 cold boot/OTA/brightness checks and RC3 cold boot and OTA regression checks passed.
- [x] Review code and remove verified dead implementations; replace deprecated hidden-flag query (target build passed).
- [x] Add project guardrails, engineering docs and regression-test policy.
- [x] Add regression coverage for font-save retries and the dark-start BSP patch.
- [x] Implement OTA and Bluetooth configuration hardening; RC3 persistent bonding, reconnection and OTA retention accepted on hardware.
- [x] Establish manual release workflow; preserve V6.2 and publish V6.3 from the exact accepted binary without recompiling.

### V6.4 — Gauge layout refinement

- [x] Confirm 1–6 configurable gauge pages, 1–4 gauges per page, and preservation of hidden settings.
- [x] Stage a geometry-based 466 × 466 [preview](docs/V6.4_LAYOUTS.md) and implement stable gauge IDs, additive persistence and the four templates; included in the RC3 owner hardware pass.
- [x] Keep existing configuration, simulated I/O and instant navigation; add host regression tests for layout combinations, slot mapping, migration and optional Bluetooth capability.
- [x] Implement the shared-perimeter three-gauge layout and independent persisted fill direction for all 24 positions.
- [x] Replace generic previews with template-specific geometry and frozen fresh CAN readings; add persistence, direction, snapshot and mock-GATT regressions.
- [x] Owner approved V6.4-rc.1 development build on December 31, 2026.
- [x] [V6.4-rc.1 target build passed](https://github.com/SlickBro26/slickbro26.github.io/actions/runs/52910388882) on December 31, 2026; all host tests, locked dependencies and artifact checks passed. No project-source compiler warnings.
- [ ] Diagnose and fix [RC1 OTA startup failure](docs/TESTING.md#v64-rc1-ota-startup-failure--2026-12-31) with regression coverage before an approved RC2 build.
- [x] Reproduce the startup failure with V6.4-diagnostic.1; matching ELF decoded to LVGL mask rendering. Prepare cache failure regression, PSRAM pool extension and first-render gate; retain lightweight diagnostics. [Details](docs/REMOTE_DIAGNOSTICS.md).
- [x] Compile RC2 and verify target integration and diagnostic ABI; hardware freeze remains open.
- [x] Implement RC3 on-demand templates, deferred swipes, actual build identity, authenticated Bluetooth memory diagnostics and regression tests.
- [x] [RC3 target build 53070787683](https://github.com/SlickBro26/slickbro26.github.io/actions/runs/53070787683) compiled, packaged, verified checksums and recovery ABI.
- [x] Owner reports all 18 V6.4-rc.3 hardware checklist items passed (January 1, 2027); see [test record](docs/TESTING.md#v64-rc3-owner-hardware-acceptance--2027-01-01).
- [x] Implement raised RC4 font scale, larger readout bounds and matching browser preview (development source only).
- [ ] Build RC4 on owner approval and verify new font sizes, fitting, render stability and retention on hardware.
- [ ] Complete [V6.4 hardware acceptance](docs/TESTING.md#v64-development-acceptance), including upgrade retention, Bluetooth, rendering, memory/NVS and OTA.
- [x] Owner approved publishing the exact RC1 Bluetooth webpage at the canonical URL for testing.
- [ ] Obtain separate approval before publishing stable V6.4.

### V7.0 — CAN expansion

- [ ] Develop the owner-selected dedicated microcontroller expansion node on the existing CAN bus, with protected automotive inputs and outputs. PCB/enclosure work is still theoretical pending review and prototype validation.
- [ ] Target 8 configurable switched-ground digital inputs, 8 low-current relay-driving outputs and 8 software-selectable analog sensor inputs.
- [ ] Keep the ECU authoritative for engine-related control decisions. Display ECU-confirmed states rather than assuming a command succeeded.
- [ ] Develop CAN I/O and sensor calibration, stale-data handling, fault detection and safe output defaults.
- [ ] Integrate oil pressure, oil temperature, fuel pressure and methanol pressure, subject to actual sensor and expansion hardware.
- [ ] Add an optional headlight/dimming input for automatic day/night profile switching.

The dash is intended for surface-level monitoring and expansion, not full tune editing or onboard datalogging. A separate Raspberry Pi running TunerStudio remains responsible for detailed logging and tuning.

## Building and contributing

This repository separates stable release tags from work in progress on version-only branches. Active development uses `v6.4`; exact candidate snapshots use names such as `v6.4-rc.1` and [`v6.3-rc.2`](https://github.com/SlickBro26/slickbro26.github.io/tree/v6.3-rc.2) and [`v6.3-rc.3`](https://github.com/SlickBro26/slickbro26.github.io/tree/v6.3-rc.3). The V6.3 tag identifies the accepted RC3 source and exact binary. `main` retains the accepted V6.3 firmware source and receives the owner-approved RC3 webpage independently of the firmware release. A development build can be tested on hardware without publishing it to `main` or changing the live configuration website.

**Firmware compilation is manual-only.** Commit and push changes freely while developing a revision; the GitHub Actions workflow runs only when explicitly requested. When ready for testing:

1. Open [Actions → ESP32-S3 firmware](https://github.com/SlickBro26/slickbro26.github.io/actions/workflows/build-firmware.yml).
2. Select **Run workflow**, choose the desired branch, enter the candidate label (e.g. rc.2), and start the build.
3. Confirm the regression tests, compilation and OTA image checks have passed.
4. Download the versioned artifact, extract it and use the application binary for OTA testing.

The workflow uses the official ESP-IDF v6.1 build environment and packages the application binary, SHA-256 checksum, build metadata and verified dependency lock file. GitHub Pages has its own independent deployment workflow; publishing documentation or the website is not a firmware build.

**Release publishing is also manual-only.** After a successful build, open [Actions → Publish firmware release](https://github.com/SlickBro26/slickbro26.github.io/actions/workflows/publish-firmware-release.yml), choose Run workflow, enter the firmware build run ID and matching final version tag (e.g. `v6.3`). Development candidates remain Actions artifacts, never GitHub releases. The workflow retrieves and verifies the existing binary, creates the tag at the exact compiled commit, and attaches the binary and verification files to the GitHub release without recompiling. It refuses to overwrite an existing tag. Download the raw `.bin` directly from [Releases](https://github.com/SlickBro26/slickbro26.github.io/releases).

A local development build can also be made from the `firmware/` directory using ESP-IDF v6.1:

```sh
idf.py set-target esp32s3
idf.py build
```

See [firmware/README.md](firmware/README.md) for USB flashing, OTA and upgrade instructions.

## Repository structure

```text
.
├── README.md                  Project overview and roadmap
├── index.html                 Live Bluetooth configuration interface
├── firmware/
│   ├── main/                  Dashboard, CAN, BLE, preferences and OTA
│   ├── web/                   Matching Bluetooth frontend source
│   ├── tests/                 Host regression tests
│   ├── version.txt            Firmware application version
│   ├── partitions.csv         OTA partition layout
│   └── CHANGELOG.md           Detailed version history
└── .github/
    ├── workflows/
    │   ├── build-firmware.yml           On-demand firmware build
    │   └── publish-firmware-release.yml  On-demand release from existing build
    └── scripts/publish-firmware-release.sh  Release validation and publishing
```

## Important limitations

This is a hobby automotive instrument under active development. Compilation and software tests do not constitute physical hardware validation. Do not rely on the dashboard for safety-critical protections, engine shutdown, methanol failsafes or vehicle control; configure those protections in the ECU or appropriate dedicated hardware. V6.2 and early V6.3 have legacy unauthenticated Bluetooth and a shared OTA password. V6.3 requires a displayed Bluetooth pairing code for new or stale pairings and a device-specific OTA password; it remembers up to three authenticated phones across restarts. The owner reports the delivered RC3 hardware checklist passed. This is not an independent security or environmental qualification. Keep the vehicle parked for configuration and updates; verify readings against TunerStudio before relying on them.

Built for an enthusiast's MicroSquirt-powered truck, with a focus on readable instrumentation, minimal dashboard clutter and straightforward configuration.
