# V15 — MS2/Extra full realtime CAN broadcasting and custom sensors

For the existing Waveshare ESP32-S3-Touch-AMOLED-1.75-B project, based on V14.
The four pages, per-slot colors/thresholds/units, splash, immediate page
switching, BLE gauge settings and on-demand OTA are retained. Partition layout,
CAN wiring, bitrate, and gauge IDs 0–42 are unchanged. No ECU control messages
are sent; the remote I/O page is still the existing local simulation.

## 1. TunerStudio: MicroSquirt MS2/Extra 3.4.4

With the vehicle parked, engine stopped, turn ignition on, connect TunerStudio
as usual, and back up the tune before changing settings.

1. CAN bus / Testmodes > CAN Parameters: Master enable = Enable. Leave
   My CAN ID (normally 0) as it was. Do not change remote I/O settings yet.
2. CAN bus / Testmodes > CAN Realtime Data Broadcasting: enable = On,
   base message identifier (decimal) = **1520**, rate = **10 Hz** initially.
   MS2 has a shared rate and individual packet On/Off choices.
3. Turn groups 00–15 On, and in **CAN Realtime Data Broadcasting 2**, turn
   on the additional supported groups listed below **if present** in your
   firmware's dialog. Leave unsupported/MS3-only groups off. Burn the changes.
4. Dash Broadcasting (simplified, ID 1512) can remain on for migration/testing,
   then turn it Off and Burn once realtime works. V15 reads both; realtime
   readings take priority per field. Do not change the realtime base ID.
5. Reconnect/power-cycle the ECU only if TunerStudio indicates it is required.

### Packet selection

| Group (decimal) | ID (decimal) | What is useful |
| --- | ---: | --- |
| 00 | 1520 | RPM, pulse widths, ECU uptime |
| 01 | 1521 | Spark advance, target AFRs, engine/injection status |
| 02 | 1522 | Baro, MAP, intake and coolant temperatures |
| 03 | 1523 | TPS, battery, AFR |
| 04 | 1524 | Knock input, EGO and air-density corrections |
| 05 | 1525 | Warmup, acceleration, fuel-cut and baro corrections |
| 06 | 1526 | Total fuel correction, VE, idle raw |
| 07 | 1527 | Cold advance and rates of change |
| 08 | 1528 | Load, flex fuel correction, MAF |
| 09 | 1529 | Oxygen-sensor voltage, ignition dwell |
| 10–12 | 1530–1532 | ECU status, secondary loads, EAE wall fuel |
| 13–15 | 1533–1535 | GPIO ADC 0–7; local ADC6/7 |
| 17–18 | 1537–1538 | Boost target/duty, MAF voltage, sequential PW |
| 26–29 | 1546–1549 | Nitrous data, CAN PWM, idle target, TPS ADC, EAE |
| 43 | 1563 | Sync-loss diagnostics, timing error |
| 46–47 | 1566–1567 | Injection angle, ethanol percentage |
| 51–52 | 1571–1572 | CPU and CAN port bits, knock retard |
| 55 | 1575 | ECU loop time |
| 57–59 | 1577–1579 | Timing corrections and injector deadtime |

All listed groups at 10 Hz are about 310 frames/sec (if available and enabled),
before any other bus traffic. Start here; verify no missed frames, then try 20
Hz if available/desired. Gauges still refresh at the V14 display rate (~10 Hz).

V15 keeps individual realtime packets for 1.5 seconds (also supports a 1 Hz
broadcast); simple packets expire after 500 ms. Missing groups/readings display
"--", not simulated values. CAN LIVE means at least one recognized ECU packet
is fresh; it does not guarantee every parameter is configured or valid.

## 2. Gauge list and derived fields

130 choices in the screen 4 channel list and the matching new BLE page.
There are ECU broadcast fields, derived gauges, retained historic placeholders,
and configurable custom channels. The source mapping is in
main/realtime_fields.inc, with special/derived mappings in main/ecu_data.c and
main/gauge_config.c. This is based on the official MS2-compatible broadcast
fields, not all MS3 fields and not the serial outpc offsets.

The ECU sends groups with fixed layouts; arbitrary TunerStudio custom.ini
expressions are calculated on the PC, and do not automatically become CAN
messages. Some fields only have useful values if the relevant ECU feature is
configured. Afterstart enrichment, historical MAT correction and spare output
placeholders remain unavailable rather than inventing data. MAF uses the
documented 650 g/s range; if your ECU uses a different MAF scale, use a custom
mapping. Idle duty is the PWM interpretation of group 06; Idle steps is its
stepper interpretation. Choose only the mode that matches your configuration.

Boost uses MAP - actual baro with full realtime broadcast; in legacy-only mode,
uses the existing fixed 101.325 kPa reference. Boost target (PSI) is target
absolute pressure minus baro; Boost target abs shows absolute target kPa.
Boost error = actual absolute MAP minus absolute target. AFR error =
actual minus target.

Injector duty uses bank 1 PW and the actual events per bank per 720 crank
degrees: PW(ms) * RPM * events / 1200. It is disabled by default since the
number of events is not in the broadcast. In the updated phone page, set
**Injector duty calculation** to the actual per-bank count; e.g. for a
four-stroke batch configuration with two squirts per cycle, alternating
normally gives one event per bank and simultaneous gives two, but verify
with the actual tune and TunerStudio duty gauge. This setting does not modify
ECU injection. At zero the dash reports "--".

## 3. Oil/fuel/meth pressure and temperature; other custom channels

The updated web/index.html keeps V14's gauge settings and adds **Custom CAN
sensors**. Connect to the dash over BLE in Chrome on Android using the HTTPS
page (replace the previously hosted index.html with this one). Select one of:

- Oil pressure (native PSI)
- Fuel pressure (native PSI)
- Oil temperature (native F)
- Methanol pressure (native PSI)
- Sensor ADC 1–4 (native V)
- Custom 1–4 (unitless until a future named/unit-specific gauge is added; map
  the value in the desired engineering unit)

Each of the twelve mappings can be enabled independently. Set the frame ID
(decimal 0–2047), zero-based byte offset, field width (1/2/4 bytes), signed or
unsigned, byte order and linear calibration. MS2 sends big-endian; use the
unsigned option for a raw ADC count. Other external 11-bit CAN senders may use
different layouts. Calibration is **raw integer × multiplier + additive
offset**. Press Save sensor mapping. It is stored independently in NVS and the
previous cached sample is invalidated. The next matching data frame updates the
gauge. Then select the named channel on screen 4/phone and configure its
range and alarms. Pressure and temperature units still convert per slot.

All mappings ship disabled. An unmapped, disabled or expired custom sensor
reads "--". Enable only channels with a real sensor wired and verified. An
enabled ADC packet alone cannot tell the display whether the physical sensor
is disconnected; a zero ADC count may be a real or invalid sample. Use proper
ECU-side fault handling; this dashboard is not engine protection.

### MicroSquirt ADC sources (base 1520)

| ECU channel | CAN ID | Byte offset | Width |
|---|---:|---:|---:|
| gpioadc0 | 1533 | 0 | 2 |
| gpioadc1 | 1533 | 2 | 2 |
| gpioadc2 | 1533 | 4 | 2 |
| gpioadc3 | 1533 | 6 | 2 |
| gpioadc4 | 1534 | 0 | 2 |
| gpioadc5 | 1534 | 2 | 2 |
| gpioadc6 | 1534 | 4 | 2 |
| gpioadc7 | 1534 | 6 | 2 |
| adc6 (SPAREADC) | 1535 | 0 | 2 |
| adc7 (SPAREADC2) | 1535 | 2 | 2 |

The raw ADC gauges display the transmitted integer word, not a presumed
voltage or engineering value. Compare raw counts with TunerStudio before
calibrating, because the shared MS2/MS3 broadcast documentation describes
generic-sensor scaling differently from raw MS2 ADCs.

Illustrative calibration ONLY: if a verified sensor gives raw 100 at 0 PSI
and raw 900 at 100 PSI, multiplier = 100/(900-100) = 0.125, offset = -12.5.
Set those numbers with the actual corresponding CAN ID/offset. Do not use
this made-up calibration with a real sensor. For oil temperature, a linear
calibration works when a sensor/controller gives linear output; a nonlinear
thermistor needs a validated lookup table or an already-linearized CAN channel.

MicroSquirt V3 has two local spare 0–5 V analog inputs, ADC6/7, if they aren't
already used for functions like baro/second O2. For all four new sensors at
once, plan additional analog I/O (for instance an MS2-compatible CAN expansion
node supplying gpioadc0–7). Do not assume the ESP32 receives four sensors simply
by enabling the packet. Keep vehicle sensors on the ECU/ECU-compatible
expander as intended; the dash only receives their data.

## 4. Build and test

Extract into a fresh directory. Build with the working ESP-IDF environment.

    idf.py set-target esp32s3
    idf.py build

If updating V14 through its CONFIG > OTA button, use the new application
binary build/megasquirt_amoled_dash.bin (not the bootloader/partition table).
Follow the existing OTA procedure. For USB use idf.py -p YOUR_COM_PORT flash.
Replace your hosted phone configuration page with the new web/index.html.

- With key on, engine off, compare RPM, battery, MAP and baro with TunerStudio.
  MAP should approximately equal baro, so displayed gauge boost near zero.
- Confirm CAN LIVE with simple broadcast disabled and check serial logs.
  RT counts and the hexadecimal group mask report expanded packet reception.
- Test each new channel against TunerStudio first; confirm missing packets
  disappear instead of holding an old value. For custom sensors compare
  at known calibration points before enabling colors/alarms.
- Do not rely on these gauges for ECU-side low-pressure shutdown, methanol
  failsafe, or other safety-critical actions.

Host tests (no ESP-IDF SDK required):
    cc -std=c11 -Wall -Wextra -Werror -I main -I tests/stubs main/ecu_data.c main/gauge_config.c main/custom_sensors.c tests/test_decode.c -lm -o /tmp/test_decode
    /tmp/test_decode
    cc -std=c11 -Wall -Wextra -Werror -I main -I tests/stubs main/ecu_data.c main/gauge_config.c tests/test_units.c -lm -o /tmp/test_units
    /tmp/test_units

Host C tests passed; browser JavaScript syntax and host-mocked GATT mapping tests passed (node tests/test_web.js). Full ESP-IDF build,
NimBLE connection, OTA, display, and live CAN hardware not tested here.
BLE remains the existing unauthenticated prototype; use it only in a trusted
environment. Nothing in V15 writes to ECU or activates real outputs.

## References
- Official CAN broadcast format: https://www.msextra.com/doc/pdf/Megasquirt_CAN_Broadcast.pdf
- TunerStudio MS2/Extra 3.4 reference (sections 15.4–15.6): https://www.msextra.com/doc/pdf/Megasquirt2_TunerStudio_MS_Lite_Reference-3.4.pdf
- MicroSquirt hardware 3.4 guide (3.5.9): https://www.msextra.com/doc/pdf/Microsquirt_Hardware-3.4.pdf
