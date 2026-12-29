**Current release: V6.1 (formerly would have been V16). See [README_V6.1.md](README_V6.1.md) for page font settings, [CHANGELOG.md](CHANGELOG.md) for the release-number history and [README_V15.md](README_V15.md) for V6.0 realtime CAN, custom sensors, BLE and OTA setup. The original project notes below include older behavior.**

# MegaSquirt AMOLED Dash

Starter ESP-IDF project for the **Waveshare ESP32-S3-Touch-AMOLED-1.75-B** (SKU 31262).

## Current features

- LVGL 9 user interface using Waveshare's maintained board-support component.
- Four touch/swipe navigable screens:
  1. Two semicircular arc gauges without needles (RPM above, boost below).
  2. Four horizontal bar gauges with prominent numeric readouts.
  3. Remote I/O mock controls (simulation only; no vehicle outputs are driven).
  4. Editable gauge configuration with NVS persistence.
- Simulated values so the UI can be tested before connecting an ECU.
- UI data model separated from the future CAN decoder and remote I/O driver.

## Hardware

- Board: Waveshare ESP32-S3-Touch-AMOLED-1.75-B, 466 x 466 CO5300 AMOLED.
- Touch: CST9217, initialized by Waveshare BSP.
- MCU: ESP32-S3R8, 8 MB PSRAM, 16 MB flash.
- CAN transceiver planned: SN65HVD230.
- Planned header signals from the current wiring plan: GPIO17 = TWAI/CAN TX,
  GPIO18 = TWAI/CAN RX. Verify against your exact board revision and wiring
  before enabling CAN.

**Important CAN note:** the project intentionally does not assume a MegaSquirt
broadcast CAN identifier or payload layout. MegaSquirt CAN broadcasting depends
on ECU family, firmware, and TunerStudio project settings. The decoder is a
stub until the exact ECU firmware and CAN broadcast configuration are confirmed.
Do not treat the simulated values as live ECU data.

## Toolchain

Use ESP-IDF **v5.5.5** (recommended, matching Waveshare's validated examples).
The board component is fetched by the ESP-IDF Component Manager.

Install ESP-IDF and activate its environment, then from this directory:

```bash
idf.py set-target esp32s3
idf.py build
idf.py -p COMx flash monitor
```

Replace `COMx` with the board's actual serial port (for example `COM7`).
On Linux use `/dev/ttyACM0` or the detected serial device.

First configure/build requires internet access so the Component Manager can
download the Waveshare BSP and its dependencies.

## UI operation

- Swipe left/right anywhere on the screen to change pages.
- Screen 1: RPM and boost.
- Screen 2: coolant, oil pressure, AFR, and intake air temperature.
- Screen 3: tap an output tile to toggle its **simulated** state.
- Screen 4: select any of six gauge positions, then select a channel from the 43-item
  MicroSquirt/MS2-Extra-oriented channel catalog. Tap NORMAL, WARNING or DANGER
  repeatedly to cycle through eight colors. LOW and HIGH independently enable
  their respective alarms. Use +/- to adjust warning/danger thresholds; tap
  ALARMS to switch to RANGE editing for display min/max. Changes save immediately
  to ESP32 NVS. Switching channels resets that slot's range and thresholds.

**Channel availability:** only RPM, boost, coolant, oil pressure, AFR, intake air,
and battery voltage are supplied by the local simulation. All other channels
show `--` (and a gray gauge) until a verified ECU CAN decoder is implemented.
The channel catalog is a selection of potentially useful parameters, **not** a
claim that each channel is exposed by every MicroSquirt firmware or wiring setup.
No CAN decoding, boost-control output, or real remote I/O driving is implemented.

**Alarm behavior:** thresholds are display-only and do not command ECU outputs.
A reading <= danger-low or >= danger-high uses the danger color; a reading <=
warning-low or >= warning-high uses the warning color. Low/high alarm monitoring
is disabled by default until explicitly enabled in Screen 4.


## Initial display values

Values are generated locally in `ecu_data.c`. They are deliberately marked
SIM in the UI. The first CAN integration step will replace the simulator with
decoded MegaSquirt data while preserving the UI API.

## Project layout

```text
main/
  app_main.c
  dash_ui.c / dash_ui.h
  gauge_config.c / gauge_config.h
  ecu_data.c / ecu_data.h
  can_interface.c / can_interface.h
  remote_io.c / remote_io.h
  CMakeLists.txt
  idf_component.yml
CMakeLists.txt
sdkconfig.defaults
```

## Next integration steps

1. Confirm exact MegaSquirt ECU family (MS1, MS2/Extra, MS3, etc.) and firmware.
2. Export/record the TunerStudio CAN broadcasting settings and confirm the
   CAN baud rate, message IDs, offsets, scaling, and byte order.
3. Implement and bench-test the CAN decoder.
4. Define remote I/O hardware, output polarity, current ratings, fusing, and
   fail-safe behavior before connecting anything to vehicle loads.

Remote outputs must use automotive-rated drivers/relays and appropriate
protection. ESP32 GPIOs and the SN65HVD230 are not load drivers.


## Gauge configuration (V4)

Screen 4 retains the POSITION and CHANNEL selectors and has three tabs:
- COLORS: independent NORMAL, WARN LOW, DANGER LOW, WARN HIGH, DANGER HIGH colors; tap a swatch to cycle through 8 palette choices (including blue).
- ALARMS: LOW ON/OFF and HIGH ON/OFF switches plus four independently adjustable threshold values. Low danger cannot exceed low warning; high danger cannot fall below high warning.
- RANGE: DISPLAY MIN and DISPLAY MAX only. These determine visual scaling, not alarm limits.

All six gauge positions are independently configurable. Changes save to NVS as slots_v2; existing slots_v1 settings are migrated on first load, retaining the original warning/danger colors for both high and low sides. Existing channel list is unchanged. Changing a channel resets that slot's thresholds and display range to defaults.

CAN data decoding and remote output hardware remain placeholders. Unsupported ECU channels display `--`.

## UI responsiveness settings

The UI uses a 10 ms LVGL display refresh period and a 1 kHz FreeRTOS tick. Screen
slide transitions are 110 ms. Bar gauge updates use `LV_ANIM_OFF` and are only
submitted when the displayed percentage changes, avoiding continuously restarted
animations while the user is swiping. These settings affect LVGL rendering cadence,
not the AMOLED panel's fixed hardware scan refresh rate.

## V5 Bluetooth Web configuration (experimental)

ESP32-S3 runs a NimBLE GATT server named **MicroSquirt Dash**. In Android Chrome, open `web/index.html` from an **HTTPS** website (e.g. publish the `web` folder as a GitHub Pages site). `file://` and ordinary `http://` pages cannot use Web Bluetooth. The page does not need internet after loading, but must originate from a secure context. Tap **Connect to Dash**, select the device, choose gauge position, edit, and tap **Save settings to dash**. It will save to NVS after a short delay. The phone remains on Wi-Fi.

The browser and ESP32 share a 34-byte binary GATT protocol (version 1) for the six existing gauge slots. All 43 channel choices are exposed; most remain unimplemented until CAN decoding. This prototype has **no BLE authentication or encryption enforcement**; nearby BLE clients can change display settings. Do not expose remote I/O or safety-critical controls over this service. BLE log transfer is not yet implemented.

ESP-IDF NimBLE is enabled in `sdkconfig.defaults`; if reusing an existing `sdkconfig`, enable Bluetooth and NimBLE via `idf.py menuconfig`. This project has not been compiled on a target toolchain; report any first build errors for API compatibility corrections.

## V6: Local Wi-Fi firmware updates (OTA)

This build adds a password-protected Wi-Fi access point and a small update webpage
served directly by the ESP32. It does **not** require internet or GitHub Pages.
BLE configuration remains separate and unchanged. The gauge and BLE continue
running during normal use; firmware updates reboot the gauge.

**First installation requires USB**, because the OTA partition table must be
flashed once. On the PC, extract this V6 project into a **new directory** (do
not copy an old `sdkconfig` or `build` folder into it). With ESP-IDF activated:

```powershell
idf.py set-target esp32s3
idf.py build
idf.py -p COM7 flash monitor
```

If upgrading an existing directory with a stale `sdkconfig`, use `idf.py
menuconfig` and select `Partition Table -> Custom partition table CSV`, with
`partitions.csv`, and enable `Bootloader config -> Enable app rollback support`.
Then rebuild and flash over USB. If you get partition/NVS errors after changing
partition tables, back up your gauge settings and use `idf.py -p COM7
 erase-flash flash`; erasing flash resets saved gauge settings.

**Before installation, change** `DASH_AP_PASSWORD` in `main/wifi_ota.c` to a
unique password (8-63 characters). The example password in the source is only
for initial bench testing. Anyone who knows the Wi-Fi password can upload
firmware; this first implementation does not have a second HTTP login.

### Updating wirelessly from a Windows PC

1. Build the **next** firmware revision on your PC with `idf.py build`.
2. Leave the dashboard installed and powered on.
3. Connect the PC's Wi-Fi to **MicroSquirt-Dash-OTA**, using the password
   configured in `main/wifi_ota.c`. Windows may say `No internet`; that's normal.
4. In a browser open **http://192.168.4.1** (HTTP is intentional for the local
   isolated access point; this page does not use Web Bluetooth).
5. Choose **`build/megasquirt_amoled_dash.bin`** from your newly built project.
   Do **not** upload `bootloader.bin`, `partition-table.bin`, or the whole ZIP.
6. Press **Upload firmware**. Keep power and Wi-Fi connected until the browser
   says the update was accepted. The gauge then reboots automatically.
7. Reconnect to the same Wi-Fi and verify the dash is running the new firmware.

Only the application binary is transferred. OTA alternates between two 6 MiB
app slots; it does not overwrite NVS settings. An update larger than the OTA
slot is rejected. Image validation runs before selecting the new firmware.
The new image is marked valid after the display initializes. With rollback
configured, images that fail to reach this point can revert to the previous
image. This is **not** a guarantee of recovery from all firmware faults.

The ESP32 is in Wi-Fi **AP mode**: your PC connects directly to the gauge, no
router or internet needed. Connecting a PC to this network may temporarily
interrupt that PC's normal Wi-Fi internet access. The phone can continue using
BLE configuration independently; the ESP32-S3 shares its radio between BLE and
Wi-Fi, so transfer performance may vary.

**Safety:** Do not update firmware while driving. Use stable vehicle power,
and don't use the gauge as the sole source of safety-critical engine warnings
until the system is validated. The Wi-Fi AP is on while the dash is powered;
future revisions can add a touchscreen-controlled OTA enable switch.

**Current limits:** CAN decoding, live ECU values, and datalogging are still
not implemented. This project has not been compiled or hardware-tested here.


### V7: On-demand OTA (memory fix)

Wi-Fi no longer starts at boot. On Screen 4 (Gauge Setup), press **ENABLE OTA**
at the bottom center. The display is blanked and LVGL refresh is paused
**before** Wi-Fi starts, avoiding repeated SPI DMA allocations. The screen
stays blank until reboot. Connect your PC to `MicroSquirt-Dash-OTA` and open
`http://192.168.4.1`, upload the application `.bin`, and wait for reboot.
The update page also provides **Cancel OTA / reboot dash** to exit without
flashing. If Wi-Fi initialization fails, the device restarts automatically.

Do not press OTA while driving. The display is intentionally unavailable
until the update succeeds or the dash is restarted. The panel is blacked
through LVGL and the refresh timer paused; this is not a hardware power-off.

**Migration:** Since V6 uses the same OTA partition table, this revision can
be installed via the V6 web updater while the V6 app is running with Wi-Fi
started. If the V6 display cannot operate with Wi-Fi enabled, USB flash V7.
