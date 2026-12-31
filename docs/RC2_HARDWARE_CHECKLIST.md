# V6.3 RC2 — final hardware acceptance checklist

Candidate build provenance: 

- [GitHub Actions run 52646623476](https://github.com/SlickBro26/slickbro26.github.io/actions/runs/52646623476) (successful, candidate `rc.2`, ESP-IDF v6.1)
- Source commit: `0c2dd1afff1fa16fdd916a12a10e240667534f82`
- SHA-256: `67d153d5c5d048e658fad15337e7f92b46a52d8c5642ad803a59429996935320`
- Binary size: 2,385,520 bytes; application OTA slot: 6,291,456 bytes.

V6.3 is a reliability closeout. The V6.4 gauge layout redesign and V7.0 remote CAN expansion are out of scope here.

## Before testing (mandatory)

- Park the vehicle, engine off for updates and CAN disconnection. Use a stable power supply and keep USB flashing access available. Do not perform configuration or firmware updates while driving. Page 3 AUX is simulated only.
- Save the prior known-working application binary and screenshots/notes of all six gauge assignments, ranges, alarms, color/alias presets, units, precision, fonts, brightness, custom CAN mappings and injector-event setting. Back up the ECU tune separately. Do not erase NVS.
- Verify the SHA-256 of the downloaded RC2 application .bin (Windows PowerShell: `Get-FileHash .\megasquirt_amoled_dash_v6.3_rc2.bin -Algorithm SHA256`). Record the exact build run/commit and hash. Do not use an RC1 or v6.2 file by mistake.
- If possible keep a serial monitor/log available for long runs and failure reproduction; use stable USB power, avoiding two incompatible power sources. Redact OTA passwords and Bluetooth passkeys from logs/screenshots.
- Use the current RC2 web configuration page at https://slickbro26.github.io/ in Chrome over HTTPS (or on a PC at localhost). Refresh the page before testing so the Security and grouped-write controls are available.

For each test mark **PASS**, **FAIL** or **NOT RUN** and include notes for failures. Don't mark tests passed based on expectations. Stop and report unexpected freezes, wrong gauge data, a failed update, boot loops, or unexpected output changes. Do not deliberately trigger unsafe engine conditions. Dedicated bench tests / simulated CAN are distinguished below.

## A. Initial update and display

- [ ] A01 **Upgrade from your working RC1/v6.2.** Enter OTA using the current (old firmware) password. Upload the verified RC2 .bin. Expect success and automatic restart; do not unplug during upload or reboot.
- [ ] A02 **Migration.** Compare all saved settings with your notes (six gauges, ranges, alarms, units, aliases, palette, fonts, brightness, CAN mappings, injector-events). No settings reset; new OTA credentials are generated separately.
- [ ] A03 **Five day-profile cold boots.** Fully power down only after saves have completed, then power on. On all five boots: no white flash, correct full-circle splash, page 1 appears without freezing.
- [ ] A04 **Five night-profile cold boots.** Set night profile, save, then repeat five cold boots. No white/full-brightness flash; stored night brightness restored.
- [ ] A05 **Page navigation.** Swipe through all four pages clockwise and counterclockwise ten times. Instant transitions, no tearing, clipping, stuck views, or accidental navigation.
- [ ] A06 **Arc direction and bar layout.** Both arc gauges fill in matching directions; all four bar values/titles/units remain correctly placed. No footer on the config page.
- [ ] A07 **Page 3 touch safety.** Begin and end ten swipes over AUX buttons; no simulated output changes. Tap each intentionally: only that output toggles. Return them to OFF.
- [ ] A08 **Brightness gesture.** On pages 1 and 2 double-tap three times each; one profile toggle per double-tap. Single tap, long press, ordinary swipe do not toggle. Confirm persistence.
- [ ] A09 **Fonts.** On-device page 4 font dialog opens/closes without page swipes; select all four size levels on each page. Inspect for clipping and restore preferred sizes, then reboot.

## B. CAN and gauge behavior

- [ ] B01 **ECU reference.** With truck parked, compare fresh RPM, MAP, TPS, AFR/target AFR, coolant, intake temperature, timing, battery, pulse width and duty cycle to TunerStudio. Use steady readings and account for display precision, asynchronous sampling and configured injector events; investigate meaningful discrepancies.
- [ ] B02 **Mixed units.** Display MAP in kPa and boost in PSI simultaneously; independently change a temperature gauge F/C. Ranges/limits convert consistently and persist. Boost is gauge pressure, not absolute MAP; check the configured reference/calculation.
- [ ] B03 **Custom broadcasts.** Verify at least one configured custom sensor value against a known ECU field or bench CAN signal. Verify signed value, byte order and scale/offset if relevant. Do not inject artificial frames into a running vehicle.
- [ ] B04 **Lost/recovered CAN.** With engine off and ignition on, disconnect only the dash CAN connection if safely accessible. Within about two seconds unavailable values show -- and NO CAN; reconnect, readings and CAN LIVE return without a reboot or fabricated values.
- [ ] B05 **Readout options.** Check automatic and 0–3 decimal precision with trailing zeros, custom per-gauge title and channel alias, hidden/below/beside units. Restore preferred values.
- [ ] B06 **Smoothing.** Compare 0% and high smoothing on a safe changing input, e.g. TPS with engine off or a bench signal. Display response changes; no stuck or non-finite readings. Restore preference.
- [ ] B07 **Threshold colors.** With a harmless steady/simulated signal, test normal and separate warn-low, danger-low, warn-high, danger-high colors by changing test thresholds/signal. Never create real unsafe oil/fuel pressure, temperature or boost conditions.
- [ ] B08 **Conditional alarms.** On a bench/safe simulated input, verify delay, AND/OR, both low/high gating, hysteresis, startup grace and alarm response from raw data despite smoothing. Host regression coverage exists; if a suitable bench signal is unavailable label individual hardware subcases NOT RUN. Restore all real alarm settings.

## C. Bluetooth and persistence

- [ ] C01 **Unpaired outside page 4.** Disconnect/forget the test device if necessary. Attempt fresh configuration from page 1 or 2; no readable/writable settings or passcode overlay interrupts normal gauges.
- [ ] C02 **Wrong code.** Open page 4, initiate a new connection, intentionally enter an incorrect code once. No configuration access; disconnect/forget stale phone bond if needed.
- [ ] C03 **Correct code.** Start new connection from page 4, enter displayed passkey in Android pairing dialog, confirm all three tabs load and code overlay clears. Do not share the code.
- [ ] C04 **Reconnect.** Disconnect, reconnect three times including a phone Bluetooth off/on cycle. Each fresh authenticated session works; without valid authentication no configuration access. Observe whether Android caches a bond or requires forgetting the device.
- [ ] C05 **Grouped gauge save.** Change a single test gauge's channel, title, units, smoothing, colors, precision and both alarm records. Save once, wait for "Saved to flash", reload all fields. No partial or wrong-slot change; other gauge untouched.
- [ ] C06 **Draft/cancel.** Change unsaved fields, reload or disconnect before Save. The previously committed values must remain. Save another intentional edit and wait for flash confirmation; disconnect, reconnect and read back.
- [ ] C07 **Palette.** Add and edit a custom RGB preset (up to 16), assign it to a test gauge, reload. Existing color indices and other presets remain intact.
- [ ] C08 **All settings persist.** Change fonts, brightness, channel alias, custom mapping and injector events; use appropriate settings for your ECU, save each, wait for Saved to flash. Reboot and read the settings back. Restore original preferences afterward.
- [ ] C09 **Second client.** With one authorized phone connected, attempt access from another compatible device. Second client must not change settings or selectors of first. If no second device mark NOT RUN.
- [ ] C10 **Password provisioned.** Display > Security: reveal the generated unique 24-character password privately. Check that an invalid short password is rejected; set your own valid 12–63 printable non-space ASCII password, save and wait for Saved to flash. Reboot and verify it persists. Do not report the password.

## D. OTA and recovery (stable power, engine off)

- [ ] D01 **Dark handoff and password.** Enter OTA from page 4. Screen goes dark before access point is usable; no white flash, lock timeout or DMA error in serial log if available. Forget the old network credential; old common password must fail and new configured password succeeds. Open http://192.168.4.1.
- [ ] D02 **Cancel.** Use Cancel OTA / reboot dash. Should return to normal splash and page 1 without reflashing or losing settings.
- [ ] D03 **Idle timeout.** Enter OTA again, leave upload page untouched and disconnect Wi-Fi. After at most about 11 minutes (10-minute inactivity timer) dashboard reboots to normal operation and AP disappears.
- [ ] D04 **Rejected input.** On a bench with USB recovery available, try a harmless invalid .bin (e.g. 2048 zero bytes). Reject, remain on old application, and allow retry. Never select bootloader, partition table or arbitrary real binaries.
- [ ] D05 **Interrupted transfer.** Stay on stable power; start upload of the verified RC2 app and stop network transfer early (not power). Optional deterministic Windows command from the firmware directory: `curl.exe --limit-rate 32k -H "Content-Type: application/octet-stream" -H "X-Dash-OTA: 1" --data-binary "@megasquirt_amoled_dash_v6.3_rc2.bin" http://192.168.4.1/update`; press Ctrl+C after 5 seconds, wait 20 seconds, then reopen the page. Dashboard must not boot an incomplete image; cancel or retry should work.
- [ ] D06 **Successful RC2-to-RC2 OTA.** Upload the same verified application using new password. Confirm acknowledgement, automatic reboot, no flash, working CAN/GUI and retained configuration/credentials. This validates the new OTA implementation, not only the old firmware's upgrade path.
- [ ] D07 **Post-update Bluetooth.** Reconnect from config page using passkey; read settings and OTA password back after upgrade. No NVS resets.

## E. Stability and sign-off

- [ ] E01 **30 minutes extended operation.** With safe power and known CAN data, observe readings and switch pages periodically while parked. No unexplained freezes, resets, stale data with active CAN, LVGL lock/DMA allocation errors, or battery/heat concerns. If driving during operational observation, only a passenger may interact.
- [ ] E02 **Final configuration restoration.** Restore every temporary test gauge/alias/color/threshold/mapping/font/brightness/injector setting; wait for saves; reboot. Verify against baseline notes and TunerStudio.
- [ ] E03 **Recovery path.** Verify you still have the known-working old binary and USB flashing access; no NVS erase is needed. Actual forced boot failure, power-cut during flash, deliberate NVS fault and rollback are dedicated bench/debug procedures only; do not attempt them on the installed running vehicle. Host fault-injection covers these separable logic paths; record any dedicated bench testing separately.

Report all results with the build run/commit/hash, any NOT RUN subcases, observation duration, and exact reproduction steps if a test fails. Do not report credentials. Final v6.3 release requires an explicit owner approval after review of results and any remaining bench-only gaps. Do not start v6.4 redesign or V7 CAN changes until v6.3 acceptance is settled.
