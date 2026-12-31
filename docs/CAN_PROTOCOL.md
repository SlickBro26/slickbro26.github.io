# CAN protocol and channel contract

V6 supports standard 11-bit, non-RTR frames only. The TWAI bus is in normal mode to acknowledge received frames; it sends no application commands. Do not switch to listen-only when the dash is the only peer without reviewing acknowledgement requirements.

## Broadcast layout

- Simplified dash: IDs 1512–1515 decimal, eight bytes each, timeout 500 ms. 1512: MAP, RPM, coolant, TPS; 1513: PW1/PW2, IAT, ignition; 1514: target AFR, AFR, EGO; 1515: battery, knock retard. See decoder for exact offsets/scaling.
- Realtime base 1520 decimal; group numbers 0–15, 17–18, 26–29, 43, 46–47, 51–52, 55, 57–59. Eight-byte frames, 1500 ms per group. See [TunerStudio setup and group table](../firmware/README_V15.md) and main/realtime_fields.inc. Realtime values take precedence over fresh simplified values for overlapping fields.
- CAN LIVE means at least one recognized ECU broadcast is fresh, not that every channel is valid. Stale channels return NAN and render --. Custom-only messages do not establish ECU connection status.
- Native decoder units: absolute MAP kPa, boost gauge PSI, temperatures °F, PW ms, RPM, AFR, battery V and ignition degrees. Boost uses realtime baro when fresh, else 101.325 kPa reference. Slot unit conversion is independent of source decoding.
- Calculated bank 1 injector duty (%) = RPM × PW1(ms) × pulses per bank per 720 crank degrees / 1200. Injection-event setting 0 disables calculation; supported integer 1–24. Confirm actual injection configuration, do not assume it from engine cylinder count.

## Custom data and compatibility

12 independent configurable mappings: 11-bit CAN ID 0–2047, width 1/2/4 bytes, offset within received payload, signed or unsigned, big/little endian; physical value = raw × multiplier + add. Timeout 1500 ms. Changing a mapping invalidates its cached value. Main/gauge_config.c, channel_options.inc, realtime_fields.inc and the matching web channel metadata share stable channel IDs 0–129. Historic unsupported choices deliberately yield NAN. Do not delete or reorder them to make lists shorter. Arbitrary PC-only TunerStudio expressions are not automatically broadcast.

V7 design must explicitly define MicroSquirt remote protocol, node IDs, data table layouts, command/feedback direction, validation, timeout, safe output states and bus load before transmitting. The ECU remains authoritative. Do not assume the 29-bit remote protocol is the same as the 11-bit broadcast format. Verify against the actual ECU firmware and bench-test with protected circuits.
