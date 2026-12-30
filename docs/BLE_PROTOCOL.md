# Bluetooth configuration contract — V6.2 / V6.3

NimBLE advertises MicroSquirt Dash. Web Bluetooth frontend is root index.html (GitHub Pages), mirrored in firmware/web/index.html; legacy-v6.1.html is the older compatible frontend. Use Android Chrome over HTTPS. V6.2 and early V6.3 use the legacy unauthenticated records; RC2 retains their formats but requires authenticated, encrypted LE Secure Connections on every configuration characteristic. On RC2, open page 4 before a new connection and enter the temporary six-digit code shown on the dash into the phone's pairing dialog. No permanent bond is intended; disconnect/reconnect and pair again (forget a stale phone bond if needed). The overlay disappears after pairing or disconnect. A single active connection owns selectors; they reset on each connection. A previously authenticated connection can remain connected when navigating to gauge pages. New BLE operations are rejected during OTA handoff.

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
| 18 | RC2 write-only grouped gauge record: 106 bytes, concatenation of base (34), kind 0 (22), low kind 1 (25), high kind 1 (25). Indexes must agree; invalid records reject the entire edit. |
| 19 | RC2 authenticated OTA password: 12–63 printable non-space ASCII bytes, no NUL on wire. Read/write; auto-generated 24 hex characters when first provisioned. |
| 1a | RC2 read-only flash-save status: 0 saved, 1 pending, 2 last save failed and retrying. |

Preference records: kind 0 gauge (22 bytes, smoothing, precision 255=auto or 0–3, unit placement, 16-byte name); kind 1 alarm (25 bytes, index slot×2+side, count, AND/OR, delay/grace deciseconds, hysteresis float32, two [channel,comparison,float32] conditions); kind 2 alias (19 bytes, 16-byte name); kind 3 palette (22 bytes, RGB and 16-byte name, append only up to 16); kind 4 brightness (6 bytes, day/night 1–100 and active profile). Names are printable ASCII, at most 15 characters plus NUL. Unit placement: 0 original, 1 hidden, 2 below, 3 beside. Condition thresholds are native channel units; hysteresis is a difference in displayed units.

Existing records must remain compatible. On incompatible changes, introduce a new packet version/characteristic with migration and update both web copies and mock GATT tests. Keep explicit length/index/range validation. RC2 web client uses selector 18 for one validated gauge edit, avoiding partial BLE writes and transient mismatched gauge/alarm snapshots. Legacy clients use individual records and may partially write. RC2 polls status 1a before showing Saved to flash. Storage continues across transient failures; a BLE disconnect does not discard already accepted changes. Existing NVS blob keys remain readable by prior versions. RC2 journals paired gauge/preferences and custom CAN/injector saves before writing the legacy blobs and replays a pending valid journal at startup. The journal is removed after all mirror commits. Loss of power before the journal is committed can still lose an unconfirmed edit; do not power off until Saved to flash. Older firmware does not replay an RC2 journal, so do not roll back mid-save. No credentials are logged or stored in the web page's local storage. Password at rest is ordinary NVS (not encrypted flash); an authenticated nearby configurator or physical device access remains trusted. No full security audit is claimed. No ECU tuning writes are implemented.
