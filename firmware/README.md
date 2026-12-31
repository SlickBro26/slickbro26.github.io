# MicroSquirt AMOLED Dash — V6.3 (development)

**V6.3 boot fix:** keep the CO5300 display dark during BSP startup, render the
existing splash before enabling the panel, and restore the saved brightness
profile. The BSP is pinned to the V6.2 CI-tested 3.0.2 version; the CMake patch
compiles a generated copy and stops if upstream boot anchors change. No new
BLE protocol or partition changes. V6.2 Bluetooth page remains compatible.
Hardware confirmation is required on cold power-on and OTA reboot.

ESP-IDF source for the **Waveshare ESP32-S3-Touch-AMOLED-1.75-B** 466×466
display, with read-only CAN telemetry for MicroSquirt MS2/Extra 3.4.4.

See [V6.2 release notes](README_V6.2.md) for the new gauge and Bluetooth
features, defaults, build instructions and test status. See
[realtime CAN setup](README_V15.md) (V6.0, previously V15) for the TunerStudio
broadcast groups, channel map, custom CAN sensor mappings and injector
duty-cycle calculation. [Release history](CHANGELOG.md) records the major.minor
version system. Previous readmes are historical.

## Four pages
1. Two equal, mirrored perimeter arc gauges, both filling left to right.
2. Four horizontal bar gauges and configurable numeric readouts.
3. Remote I/O **simulation only**; no vehicle outputs are driven.
4. Existing gauge configuration and on-demand OTA; no new controls added.

A gauge showing `--` does not have a fresh reading. No simulated engine data
is substituted for live CAN. No logging is added; the Raspberry Pi remains
the datalogging device. Physical CAN I/O expansion is planned for V7.

## Build and flash

Use your existing ESP-IDF v6.1 environment (target esp32s3). Extract the ZIP
to a fresh directory so sdkconfig.defaults is applied:

    idf.py set-target esp32s3
    idf.py build

For a dash that already has the OTA partition layout, follow the existing OTA
procedure. For RC2, open page 4 and pair the phone with the displayed code. Read/change the device-specific Wi-Fi password in Bluetooth Display > Security and wait for Saved to flash. With the vehicle parked, go to page 4 > ENABLE OTA. The display
blanks until reboot. Connect your PC to the MicroSquirt-Dash-OTA Wi-Fi network
using the password from Bluetooth Display > Security (RC2) or the legacy configured password (v6.2), open http://192.168.4.1 and
upload **build/megasquirt_amoled_dash.bin** (not a bootloader or merged image).
Alternatively, use idf.py -p COMx flash monitor over USB. Do not erase flash
if you want to preserve NVS settings. No partition changes in this revision.

Open the updated web/index.html from your existing HTTPS host using Chrome
on Android. The Bluetooth connection is separate from your phone's Wi-Fi.
For RC2 testing, host the branch HTML over HTTPS without changing the main GitHub Pages configuration. Legacy V6.2 remains supported; RC2 security/password controls require RC2 firmware.

**Safety:** The dash is an auxiliary information display, not a primary
engine-protection system. Configure protections in the ECU. Legacy BLE is unauthenticated; RC2 requests authenticated pairing. Use only in a trusted environment. Do not configure the dash or
perform an OTA update while driving.

Historical initial setup/OTA notes: [README_LEGACY.md](README_LEGACY.md).

## Automated build

The firmware lives in this directory; the root index.html is the public
Bluetooth configuration page. GitHub Actions runs the host regression tests,
builds for ESP32-S3 using the official ESP-IDF v6.1 container, checks the
image and OTA slot size, and uploads the OTA application binary, checksum and
build metadata on success. Download the artifact from the successful workflow
run and extract the versioned application .bin; do not flash the ZIP itself.
The compiled application is not a hardware test.

The tracked dependencies.lock is from the successful V6.3 build. CI rejects any resolution changes; review and approve deliberate updates first. The root page should match the firmware/web/index.html for
the released version.
