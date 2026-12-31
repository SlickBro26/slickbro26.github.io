# MicroSquirt AMOLED Dash — V6.4 development

Stable baseline: [V6.3 release](https://github.com/SlickBro26/slickbro26.github.io/releases/tag/v6.3). V6.4 development adds configurable gauge pages, fill direction and snapshot previews to the accepted baseline. [V6.4-rc.1](https://github.com/SlickBro26/slickbro26.github.io/actions/runs/52910388882) compiled successfully using ESP-IDF v6.1; the binary and archive checksums were verified. Hardware validation remains pending.

**V6.3 stable:** The owner accepted the exact RC3 build on hardware and approved release on December 30, 2026. Dark splash startup, OTA reliability/security, authenticated persistent BLE bonding, grouped configuration saves, NVS retries and pinned dependencies are documented in the [stable acceptance record](../docs/TESTING.md#v63-stable-acceptance--2026-12-30). Extended bench-only tests remain pending.

ESP-IDF source for the **Waveshare ESP32-S3-Touch-AMOLED-1.75-B** 466×466
display, with read-only CAN telemetry for MicroSquirt MS2/Extra 3.4.4.

See [V6.2 release notes](README_V6.2.md) for the new gauge and Bluetooth
features, defaults, build instructions and test status. See
[realtime CAN setup](README_V15.md) (V6.0, previously V15) for the TunerStudio
broadcast groups, channel map, custom CAN sensor mappings and injector
duty-cycle calculation. [Release history](CHANGELOG.md) records the major.minor
version system. Previous readmes are historical.

## Gauge pages

V6.4 supports 1–6 gauge pages, each with 1–4 gauges, followed by the fixed Remote I/O simulation and Configuration pages. The default remains the V6.3 two mirrored arcs plus four horizontal bars. Single-gauge pages have a large 250° sweep; three-gauge pages share one perimeter with an upper arc and two lower arcs. All 24 stable position IDs retain their independent settings when hidden. New layout and fill direction controls are in the matching Bluetooth frontend; the selected gauge preview uses the frozen CAN snapshot at connection. See [V6.4 layout documentation](../docs/V6.4_LAYOUTS.md) and [acceptance checklist](../docs/TESTING.md#v64-development-acceptance).

A gauge showing `--` does not have a fresh reading. No simulated engine data
is substituted for live CAN. No logging is added; the Raspberry Pi remains
the datalogging device. Physical CAN I/O expansion is planned for V7.

## Build and flash

Use your existing ESP-IDF v6.1 environment (target esp32s3). Use a fresh checkout so sdkconfig.defaults is applied:

    idf.py set-target esp32s3
    idf.py build

For a dash that already has the OTA partition layout, follow the existing OTA
procedure. Open the final Configuration page (page 4 by default) and pair a new phone with the displayed code; a remembered authenticated phone can reconnect without another code. Read/change the device-specific Wi-Fi password in Bluetooth Display > Security and wait for Saved to flash. With the vehicle parked, go to Configuration > ENABLE OTA. The display
blanks until reboot. Connect your PC to the MicroSquirt-Dash-OTA Wi-Fi network
using the password from Bluetooth Display > Security (V6.3) or the legacy configured password (v6.2), open http://192.168.4.1 and
upload **build/megasquirt_amoled_dash.bin** (not a bootloader or merged image).
Alternatively, use idf.py -p COMx flash monitor over USB. Do not erase flash
if you want to preserve NVS settings. No partition changes in this revision.

Open the updated web/index.html from your existing HTTPS host using Chrome
on Android. The Bluetooth connection is separate from your phone's Wi-Fi.
Use the single current HTTPS GitHub Pages interface for V6.3. The new V6.4 controls require V6.4 firmware; the exact RC1 frontend is now published at the canonical URL with owner approval for testing. V6.3 configuration remains available through capability detection. The security/password controls require V6.3 or later firmware; legacy versions are archived in their original Git branches/tags.

**Safety:** The dash is an auxiliary information display, not a primary
engine-protection system. Configure protections in the ECU. Legacy BLE is unauthenticated; V6.3 requires authenticated encrypted links and remembers paired phones. Use only in a trusted environment. Do not configure the dash or
perform an OTA update while driving.

Historical initial setup/OTA notes: [README_LEGACY.md](README_LEGACY.md).

## Automated build

The firmware lives in this directory; the root index.html is the Bluetooth configuration frontend source (published only from the approved public branch). GitHub Actions runs the host regression tests,
builds for ESP32-S3 using the official ESP-IDF v6.1 container, checks the
image and OTA slot size, and uploads the OTA application binary, checksum and
build metadata on success. Download the artifact from the successful workflow
run and extract the versioned application .bin; do not flash the ZIP itself.
Development candidates use a frozen branch such as v6.4-rc.1 and a manual build label rc.1. They are Actions artifacts, not GitHub releases. The compiled application is not a hardware test.

The tracked dependencies.lock is from the successful V6.3 build. CI rejects any resolution changes; review and approve deliberate updates first. The root page should match the firmware/web/index.html for
the released version.
