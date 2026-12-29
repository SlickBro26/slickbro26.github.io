# V6.2 — Gauge housekeeping and Bluetooth configuration

This is a minor revision of V6.1. No CAN IDs, broadcast groups, physical
I/O, partition layout, logging, splash artwork, swipe navigation animation or
gauge geometry changes. Page 3 is still a simulation, not actual remote I/O.
All new settings are in the phone interface, other than the deliberate
double-tap brightness shortcut on pages 1 and 2.

## Gauges tab

Choose one of six gauge positions. Layout, Colors and Alarms are separate
subtabs. Save gauge writes all three sections for the selected position.
Drafts survive switching sections or positions during the same connection;
Save each edited position individually. Reload discards the selected
position's pending edits. Reconnecting reads the dash again.

- **Arc direction:** the lower arc is in LVGL reverse mode, so it fills
  left-to-right as the upper arc does. Its diameter and angles are unchanged.
- **Smoothing:** 0–95% in 5% steps. For a valid reading, each approximately
  100 ms UI update applies EMA: filtered += (1 - smoothing/100) ×
  (raw - filtered). 0% is direct; 95% is heavily damped. The numeric and bar
  or arc readings share the filtered value. First valid data after startup,
  channel/config changes or a stale reading starts from the fresh value.
  Smoothing does not alter the alarm inputs or ECU.
- **Precision:** Automatic preserves the former 0/1 decimal policy;
  manual 0–3 decimal places. Trailing zeros retained. Ranges and thresholds
  are stored as floats, independently of displayed precision.
- **Naming:** Slot override > global channel alias > original ECU name.
  Names support up to 15 printable ASCII characters. Empty text restores the
  next fallback. Channel options retain original ECU names/IDs.
- **Units:** Original layout preserves V6.1, including the mirrored lower
  unit above its value and bar units beside their values. Hidden, Below and
  Beside are also available per slot. Explicit Below is literally below the
  numeric value on both arcs. Explicit Beside uses compact symbols such as
  16°, 195°F, 75 PSI and 80%. Unit conversion (F/C, PSI/kPa) is per gauge
  and converts the display range, thresholds and hysteresis as appropriate.
  Condition values stay in native ECU channel units.
- **Colors:** Five independent preset assignments: normal, warning low,
  danger low, warning high, danger high. Changing the palette entry changes
  all gauges using that entry. The on-device color button continues cycling
  through the available preset slots; RGB editing is phone-only.

### Conditional alarms

Each low and high side can be enabled independently, with its own two
thresholds, one/two optional channel-based conditions, AND/OR logic, trigger
delay, startup grace period and hysteresis. Both warning and danger
thresholds are tracked independently so danger gets its own timer, not the
warning's timer. The original priority is danger before warning, low before
high at equal severity.

- Delay and grace are in seconds (0–600, 0.1-second resolution).
- Startup grace begins after fresh RPM is at least 400; the grace timer
  resets if RPM drops below that or is unavailable. A grace of 0 disables
  this gate; alarms can operate even while the engine is stopped.
- Conditions use raw/native units: e.g. RPM > 1200 AND TPS ≥ 50.
  Operators >, <, ≥, ≤, = and ≠ are available. Equality uses a 0.0001 native
  unit numerical tolerance. No enabled conditions means unconditional.
  If any selected condition is unavailable, the side is disabled rather
  than treating a missing channel as zero. This also applies to OR.
- Hysteresis is a nonnegative difference in gauge display units: a low
  alarm clears above threshold + hysteresis; a high alarm clears below
  threshold − hysteresis. A false gate or stale gauge reading resets the
  associated timers/state. Trigger delay requires the threshold to be
  continuously crossed until enough time elapses.
- New conditions/delay/grace/hysteresis default off (zero), keeping existing
  basic alarms. Reassigning the gauge channel resets its alarm thresholds
  and advanced alarm modifiers to defaults. Changing units preserves the
  physical thresholds and converts hysteresis as a difference.
- These are **visual indications only**, not ECU protection or control.

## Display tab

- Brightness: Day (100% default) and Night (25% default), both adjustable
  1–100%. Set the active profile or double-tap the gauge pages. Touch presses
  must be short, with limited movement; pairs complete within 350 ms. Swipes,
  long presses and page transitions cancel the pair. Active profile is saved
  and restored. No headlight input yet (planned for V7). Reload the brightness
  panel to read the selected profile if it was changed on the display.
- Fonts: four existing page font settings, Small through Extra large.
  Text is fit to its available space; original page geometry is unchanged.
- Palette: eight original shared presets (below), expandable to 16. Select a
  preset, enter a name, set RGB using the native color picker or type a
  #RRGGBB value, press Save preset. Add one new preset at a time and save it
  before creating the next one. Original presets can be edited; their stable
  indices are preserved so existing gauges remain assigned. There is no
  delete/reorder operation. An unavailable reading remains gray even if
  the Gray palette preset is edited.

| Original name | RGB |
|---|---|
| Cyan | #25C9E8 |
| Orange | #FF9B42 |
| Green | #43D18B |
| Red | #F05252 |
| White | #F2F6FA |
| Blue | #4285F4 |
| Yellow | #F5D45D |
| Gray | #8795A4 |

## Channels tab

- Names: global channel aliases. Select an original ECU channel and set the
  preferred name. A per-gauge override takes precedence.
- CAN sensors: existing 12 custom mapping slots, grouped calibration
  controls shown only while enabled. CAN decoding and native calibration
  unit choices unchanged from V6.0.
- Engine: existing actual injection pulses per bank per 720° crank cycle.
  For actual two pulses per cycle, enter 2; verify against TunerStudio.

## Upgrade and test

The persistent V6.1 slots_v3, sensor maps, injector event count and page fonts
retain their previous wire/storage formats. New preferences store separately
in NVS dash_prefs/prefs_v1. Palette indices 0–7 keep the original RGB values
on upgrade. Added settings default as described above. NVS saves are
deferred to the app loop (typically 100 ms). Allow a moment after saving
before power-off. If a BLE save is interrupted, some records may have been
applied; reload and verify before retrying. Downgrading to old firmware
after assigning a new palette slot (8–15) may reset affected gauges; the
older version cannot interpret those colors.

Use the build and OTA instructions in README.md. Replace the hosted
web/index.html with the supplied file before using the new phone interface.
If Chrome cannot detect the new characteristic after OTA, disconnect,
reload the page and reconnect. Older web versions cannot edit these new
settings; the new UI requires firmware V6.2. Your build folder and sdkconfig
should not be copied into the ZIP.

Suggested bench test, before using on the truck:
1. Confirm boot logo, four-page navigation and both matching arc directions.
2. Check original gauge assignments and CAN status; compare readings with
   TunerStudio. Test no-CAN/stale behavior.
3. Save a changed smoothing, decimal setting, unit placement and name.
4. Set temporary, non-safety-critical warning thresholds and conditions,
   verify timing/hysteresis while comparing live data, then restore settings.
5. Save an RGB preset, use it on two gauges, edit it and verify both update.
6. Try both brightness profiles, double-tap while stationary, check swipes
   do not change brightness; verify remote I/O swipes do not toggle outputs.
7. Reboot and confirm settings, including active profile and palette, remain.
8. Confirm OTA can still be enabled and completed normally.

## New BLE preference record API

Existing characteristics a1000012–a1000016 retain their wire formats.
a1000017-8e2a-309e-434e-675b813a2091 is a new read/write multiplexed
characteristic. Write two bytes [kind,index] to select; read or write an
entire record beginning [version=1,kind,index]. All integer/float fields
are little-endian. Names are fixed 16-byte, NUL-terminated printable ASCII.

| Kind | Index | Length | Remaining fields |
|---|---|---:|---|
| 0 gauge | 0–5 | 22 | smoothing u8, precision u8 (255 auto), placement u8 (0 original/1 hidden/2 below/3 beside), name[16] |
| 1 alarm | slot*2 + side (0 low, 1 high) | 25 | count u8, use_or u8, delay deciseconds u16, grace deciseconds u16, hysteresis f32, 2 × (channel u8, operator u8, value f32) |
| 2 alias | 0–129 | 19 | name[16] |
| 3 palette | 0–15 | 22 | red u8, green u8, blue u8, name[16]; empty name on unallocated read; append only |
| 4 brightness | 0 | 6 | day u8, night u8, active u8 (0 day/1 night) |

Operator indices: GT, LT, GE, LE, EQ, NE (0–5). Gauge base settings retain
the 34-byte V2 packet; color index validation now uses active palette count.

## Validation

Host regression tests and new tests:
    cc -std=c11 -Wall -Wextra -Werror -I main -I tests/font_stubs -I tests/stubs main/page_fonts.c tests/test_page_fonts.c -o /tmp/test_page_fonts
    /tmp/test_page_fonts
    cc -std=c11 -Wall -Wextra -Werror -I main -I tests/stubs main/ecu_data.c main/gauge_config.c main/custom_sensors.c tests/test_decode.c -lm -o /tmp/test_decode
    /tmp/test_decode
    cc -std=c11 -Wall -Wextra -Werror -I main -I tests/stubs main/ecu_data.c main/gauge_config.c tests/test_units.c -lm -o /tmp/test_units
    /tmp/test_units
    cc -std=c11 -Wall -Wextra -Werror -I main -I tests/prefs_stubs -I tests/stubs main/dash_preferences.c main/gauge_config.c main/ecu_data.c tests/test_preferences.c -lm -o /tmp/test_preferences
    /tmp/test_preferences
    node tests/test_web.js

All these passed. The web test exercises the actual webpage script in a
mock DOM/GATT environment. Optional tests/test_web_browser.js requires Node,
Playwright and a working Chromium install; the installed browser launcher on
the development environment lacked its executable, so a live mobile browser
render was not verified. Run with CHROMIUM_PATH set if needed.

The full ESP-IDF SDK and actual ESP32 hardware were not available here, so
the source has not been compiled for ESP32-S3 or flashed/tested on the
Waveshare display. The brightness implementation uses Waveshare's documented
bsp_display_brightness_set API. Actual touch timing, RGB appearance, font
fitting, BLE transport and OTA behavior need bench verification.
