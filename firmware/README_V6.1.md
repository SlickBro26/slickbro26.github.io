# V6.1 — Independent page font sizing

This is the minor update to V6.0 (previously V15). The original four screens,
CAN broadcast decoder, custom sensor mapping, units, alarms, I/O simulation,
BLE gauge settings, OTA process and partitions are unchanged. No CAN outbound
messages or local/remote sensor I/O have been added.

## On the display

1. Swipe to page 4, GAUGE SETUP.
2. Select the existing RANGE section.
3. Tap **PAGE FONTS** beneath DISPLAY MAX.
4. Select SMALL / DEFAULT / LARGE / X-LARGE for each of the four pages using
   the minus and plus buttons. Changes are applied immediately; DONE closes
   the editor. RESET ALL restores just the font sizes.
5. The font settings are written to NVS by the app task shortly afterward
   (normally within 100 ms). Existing saved gauge/sensor settings are untouched.

The font editor is an overlay, not a fifth swipe page. While open, use DONE to
return to gauge setup. The original DEFAULT preset uses V6.0's actual
Montserrat 14/16/20/28 sizes, including the former 20 px bar-gauge readouts.
The presets request these different sizes for the four original font roles:

| Preset | 14 role | 16 role | 20 role | 28 role |
|---|---:|---:|---:|---:|
| Small | 12 | 14 | 16 | 24 |
| Default | 14 | 16 | 20 | 28 |
| Large | 16 | 18 | 22 | 32 |
| Extra large | 18 | 20 | 26 | 36 |

Non-default sizes are fitted to existing label/button bounds. Long gauge names
and especially small footer labels may cap at a smaller font. The layout,
arcs, bars, button hit areas, swipe direction and default appearance are not
rescaled. The two configuration dropdowns also use the page 4 setting.

## From your phone

Replace the hosted web/index.html with this version. Connect to the display
over BLE as before, find **Page font size**, select the four presets, and
press Save page font sizes. The on-device and phone editors read/write the
same preferences. Reload font sizes reads existing settings.

The additional optional characteristic has UUID
a1000016-8e2a-309e-434e-675b813a2091. It is a five-byte read/write packet:
[1, page1, page2, page3, page4], with each level 0–3. It does not change
the existing gauge configuration or custom CAN sensor BLE packet formats.
An older firmware without this characteristic leaves only the new font
fieldset disabled; previous features of the webpage still work as before.

## Building

Extract to a **fresh folder** to ensure the new font flags in
sdkconfig.defaults are applied. In your ESP-IDF shell:

    idf.py set-target esp32s3
    idf.py build

If reusing the old sdkconfig, ensure Montserrat 12,14,16,18,20,22,24,26,28,
30,32,34,36 are enabled under LVGL font settings. If an optional font is
disabled, the code falls back to the next available smaller font. No changes
to the ESP32 target, partitions or CAN wiring. Use the usual USB or OTA app
binary (build/megasquirt_amoled_dash.bin). Use README_V15.md for the full CAN
setup, now called V6.0. The new version string in the ESP-IDF application
metadata and boot log is 6.1; see CHANGELOG.md.

## Tests and limitations

Host tests:
    cc -std=c11 -Wall -Wextra -Werror -I main -I tests/font_stubs -I tests/stubs main/page_fonts.c tests/test_page_fonts.c -o /tmp/test_page_fonts
    /tmp/test_page_fonts
    cc -std=c11 -Wall -Wextra -Werror -I main -I tests/stubs main/ecu_data.c main/gauge_config.c main/custom_sensors.c tests/test_decode.c -lm -o /tmp/test_decode
    /tmp/test_decode
    cc -std=c11 -Wall -Wextra -Werror -I main -I tests/stubs main/ecu_data.c main/gauge_config.c tests/test_units.c -lm -o /tmp/test_units
    /tmp/test_units
    node tests/test_web.js

All host tests passed, including the simulated NVS persistence and BLE packet
logic. No full ESP-IDF SDK build or physical AMOLED/Bluetooth test was
available here. Check all four presets, especially Extra large, using actual
long channel names and values on the display. Confirm after a power cycle.
