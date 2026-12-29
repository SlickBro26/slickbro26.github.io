# Bluetooth configuration contract — V6.2 / V6.3

NimBLE advertises MicroSquirt Dash. Web Bluetooth frontend is root index.html (GitHub Pages), mirrored in firmware/web/index.html; legacy-v6.1.html is the older compatible frontend. Use Android Chrome over HTTPS. Both V6.2 and V6.3 use the same config protocol. Current writes are unauthenticated; use only in a trusted environment.

Service/characteristic UUIDs share a base defined in main/ble_config.c and web/index.html. Use the exact UUID bytes there; suffix labels below refer to the frontend UUID helper's selector. All float32/u16 fields are little-endian (CAN frame byte order is separate).

| Selector | Record |
| --- | --- |
| 11 | Primary service |
| 12 | Slot selection, 1 byte (0–5) |
| 13 | Base gauge record, version 2, 34 bytes: version, slot, channel, 5 color indices, flags (low/high), unit choice; six float32 (min, max, warnLow, dangerLow, warnHigh, dangerHigh) |
| 14 | Custom map: 1-byte selector; 16-byte v1 record [version,index,flags,width,offset,reserved,id u16,scale f32,add f32]. Flags: enabled/signed/little endian. |
| 15 | Injector events, float32; integer 0–24 |
| 16 | Font record [1,page1,page2,page3,page4], levels 0–3 |
| 17 | Advanced preference multiplexer, 2-byte kind/index selector then v1 record [1,kind,index,payload...] |

Preference records: kind 0 gauge (22 bytes, smoothing, precision 255=auto or 0–3, unit placement, 16-byte name); kind 1 alarm (25 bytes, index slot×2+side, count, AND/OR, delay/grace deciseconds, hysteresis float32, two [channel,comparison,float32] conditions); kind 2 alias (19 bytes, 16-byte name); kind 3 palette (22 bytes, RGB and 16-byte name, append only up to 16); kind 4 brightness (6 bytes, day/night 1–100 and active profile). Names are printable ASCII, at most 15 characters plus NUL. Unit placement: 0 original, 1 hidden, 2 below, 3 beside. Condition thresholds are native channel units; hysteresis is a difference in displayed units.

Existing records must remain compatible. On incompatible changes, introduce a new packet version/characteristic with migration and update both web copies and mock GATT tests. Keep explicit length/index/range validation. Configuration changes are individual GATT transactions; multi-record saving is not atomic. Do not silently drop failed writes. No ECU tuning writes are implemented.
