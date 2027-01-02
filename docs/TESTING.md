# Testing and release acceptance

## Non-negotiable regression policy

For every bug fix: capture the failure, add a test that would fail on the original version, fix it, demonstrate the test passes and keep it in the default host suite or relevant automated integration suite. For hardware-only issues add a repeatable hardware test with pass/fail criteria and automate the separable logic where feasible. Record original failure, reproduction conditions, new test name and actual result. Tests that have not run are pending, not passed.

## Host suite

Run from firmware: bash tests/run_host_tests.sh (C11 compiler, Node.js, Python 3 and CMake required). This is a local host test, not ESP32 target compilation. It includes:
- test_decode.c — legacy/realtime fields, custom mappings, signedness/byte order, stale data, invalid frames, wrap and injection events.
- test_units.c — slot unit conversion and limits.
- test_preferences.c — NVS migration, aliases, RGB, smoothing, precision, brightness, conditions, delay, grace, hysteresis, missing data and timer wrap.
- test_page_fonts.c — packet validation, defaults, independent sizes, persistence and retries after NVS open/set/commit failure; RC4 raised targets for every role and invalid-ID fallback.
- test_rc4_fonts.py — static glyph-resource coverage and bitmap offsets, vertical text bounds, fixed-page default scaling and browser geometry contracts.
- test_web.js — mocked DOM/GATT script, packets, palette, drafts, fonts, mapping, grouped RC2 writes, flash acknowledgement / timeout and password validation.
- test_rc2.c — NVS open/set/commit failure injection, latest edit wins, coherent custom sensor snapshot, interrupted paired-record save journal replay, credential generation/recovery/validation, grouped gauge validation, padding, BLE session isolation, RC3 pairing and bond-replacement authorization policy, OTA deadlines and failure-order checks.
- test_padding.c — exact regression for padding and unused string bytes falsely resetting EMA and alarm timers; fails against original source and passes on RC2.
- test_rc2_contract.py — source-level integration guards for security flags, RC3 bond persistence and stale-peer replacement, OTA order, reboot handling, workflow/lockfile and mirrored web files.
- test_blank_boot.py — runs actual CMake patch on a synthetic BSP input; verifies dark commands and rejection of missing or duplicate anchors. It cannot prove panel output.
- test_web_browser.js — separate Playwright/Chromium mobile DOM + fake GATT test; run from firmware with Node + Playwright and installed Chromium (optional CHROMIUM_PATH). Not in default suite; real Bluetooth remains hardware-only.

V6.3 review: page-font retry test failed on unchanged original code and passed after fix; existing five host groups passed with the obsolete functions removed, and CMake patch fixture passed. Browser DOM/real Bluetooth and target compile are not claimed by this review.

## Hardware checklist — compare V6.2 with V6.3 RC

Park vehicle, maintain safe power, back up gauge configuration and ECU tune. Use the [V6.2 release](https://github.com/SlickBro26/slickbro26.github.io/releases/tag/v6.2) and approved V6.3 RC binary; record tag, checksum, commit, SDK, ECU settings, observed failures and serial logs. Never flash while driving.

| Test | Pass criterion |
| --- | --- |
| V6.2 baseline | Boot normally, verify all six gauges against known ECU values; record existing bugs before updating. |
| Cold boot (repeat at least 10 times) | No white flash or frozen splash; splash fills circle and transitions to page 1. |
| OTA reboot and night mode | Splash appears at stored brightness without full-brightness flash, UI resumes; rollback/recovery remains usable. |
| Swipe all four pages repeatedly | Instant transitions; no tearing, stuck screen or unexpected brightness change. |
| Page 3 swipe over AUX | Starting, crossing and releasing a swipe on buttons never changes simulated output; intentional taps toggle only one. |
| Double-tap pages 1 and 2 | Toggles day/night once; single tap, swipe and long press do not toggle; selected profile persists. |
| Font overlay on page 4 | Open/close, change every page size, verify text fits; swipes do not change pages while dialog is visible. Reboot and verify. |
| BLE config | Connect/reload/save across three tabs; gauge/alias names, unit placement, decimal zeros, RGB presets and font changes persist after reboot; old settings survive upgrade. |
| CAN | Compare representative channels with TunerStudio, including RPM, MAP, boost, AFR, temp and duty; disconnect/reconnect CAN; stale values show -- and recover. |
| Alarms | Simulated/bench sensor input crosses thresholds while smoothing is high; raw warning/danger, gating, delay, hysteresis and startup grace behave as configured. Do not deliberately provoke unsafe engine conditions. |
| OTA | With gauge parked and stable power, enable OTA, ensure display/refresh suspends, upload valid app binary; cancel/reboot path works. Check logs for DMA/lock issues. |
| Stability | Extended normal operation and repeated boot, monitor error logs, display locks and missed CAN frames. |

## Owner-reported RC1 hardware validation — 2026-12-29

The owner reports testing firmware identified as v6.3-rc.1 on the Waveshare dash in comparison with v6.2. **23/23 checklist items passed**, with no failures reported. All settings were retained during the update from v6.2; the cold-boot white flash fix worked perfectly.

| Category | Passed checks |
| --- | --- |
| Startup and display (6/6) | Cold boot without white flash; repeated power cycles without freezing; correct splash image; instant page switching without tearing; matching arc fill directions; day/night brightness double-tap. |
| Gauge functionality (8/8) | Correct CAN values compared with TunerStudio; custom CAN broadcast channels; per-gauge unit conversion; gauge smoothing; decimal precision and trailing zeros; custom names and unit positioning; warning, danger and conditional alarms; font sizing. |
| Bluetooth configuration (4/4) | Connect and reconnect from phone; read and modify configuration; custom RGB color presets; settings retained after power cycle. |
| OTA and reliability (5/5) | Enter OTA mode from configuration page; upload firmware successfully; normal reboot after updating; recover after interrupted CAN communication; no freezes during extended operation. |

**Provenance:** the published v6.2 baseline is [v6.2](https://github.com/SlickBro26/slickbro26.github.io/releases/tag/v6.2), commit a51cce437cbc4f0a0435616f109e638f62dbdb04. The owner identified the tested candidate as v6.3-rc.1. At recording time GitHub has no release/tag with that name; the accessible successful V6.3 development workflow [52440360928](https://github.com/SlickBro26/slickbro26.github.io/actions/runs/52440360928) built commit cd3ad449a8b3b16c5c8b663128e1a8973cfaded0, which predates the closeout commit 4b9602ed3759bce5cdf971ceb4101475b8ef6c61. The exact flashed RC1 build commit and binary SHA-256 have not been supplied or independently matched; do not attribute these results to a particular source commit or publish an untested artifact on this basis.

This is an owner-reported physical result, not an automated test run. Specific repetition counts, serial logs, independent AUX swipe cancellation, OTA cancellation/rollback, injected NVS failures and detailed alarm edge cases were not separately reported. Keep the more detailed checklist above for RC2 and subsequent candidate verification. Remaining code-review issues are open until fixed and verified.

## Release gates
1. Review diff, tests, docs and compatibility. No full target build until owner approval.
2. Manually run ESP32-S3 firmware workflow for exact development commit. Check host suite, SDK build/link, warnings, image and size.
3. Label development builds rc.N in the manually dispatched Actions workflow; retain artifact and checksum. Do not publish RC GitHub releases. Record exact run, commit and binary checksum.
4. Owner performs physical tests and reports results; fix regressions with new tests; rebuild only after approval.
5. Merge accepted changes into main only with permission. Publish final stable tag from the exact tested build; release notes distinguish software and hardware checks. If merge alters code, retest relevant behavior. Do not overwrite a tag or a previous binary.


## RC2 additional bench acceptance (historical candidate)

Use the new candidate artifact, not an earlier binary. Repeat all 23 owner checklist checks, including upgrade settings retention and cold boot. Record actual build SHA and checksum.

| Test | Pass criterion |
| --- | --- |
| New BLE pairing | On pages 1–3 an unpaired connection cannot access settings and no passcode interrupts the gauge. Open page 4, connect Chrome, enter displayed code in Android prompt. Incorrect code / unauthenticated GATT read/write rejected. Correct code works; reconnect prompts again, including after phone Bluetooth toggle. |
| Grouped edit and second client | Set a channel, name, smoothing, thresholds and both conditions together; read them back and power-cycle after Saved to flash. Second phone cannot change selectors or write during first session; disconnect does not leave stale selector. |
| Password provisioning | Under Display > Security, reveal the unique password, verify the old shared default does not connect, change to a valid password and wait for Saved to flash. Reboot, read it back, join OTA using that password. Repeat after another OTA. Keep password private. |
| OTA handoff | On page 4 tap ENABLE OTA. Display goes dark without white flash, DMA errors or lock error; Wi-Fi comes up only after blanking. Simulate failed lock or save on a bench/debug build; Wi-Fi must stay off and UI remains usable. |
| OTA interruption | Parked with stable power; begin upload, disconnect PC Wi-Fi, then reconnect. After 15 seconds without progress the upload aborts and can be retried. Invalid/oversize application must not install. |
| OTA normal/cancel/idle | Successful upload selects valid app and reboots; POST cancel restarts without flashing; inactivity for 10 minutes exits OTA. Power off only after save/update has finished. Validate rollback on a dedicated bench with a deliberately failed candidate, not on a running vehicle. |
| Dependency and warnings | Approved target build must pass exact lockfile check, all host tests including CMake fixture and produce no new project-source warnings. Inspect current compiler output; no claim about warnings before target build. |

Host tests cannot exercise physical LCD DMA/lock behavior, pairing, flash wear, actual NVS power-loss behavior, Wi-Fi radio or bootloader rollback. Optional mobile DOM test also needs Chromium; run it when its executable is installed. Recovery-journal replay is verified using stubbed storage interruptions, not physical power cuts. Settings changed before a journal commits are not guaranteed durable; never downgrade mid-save.


## RC3 focused Bluetooth acceptance (owner accepted)

2026-12-30: Owner reports RC2 hardware testing complete; only concern is Bluetooth. About four out of five connection attempts do not produce the Android passkey prompt, preventing connection. When the prompt appears, pairing works. RC2 disabled bonding, so reconnects always require fresh authentication. The repeated prompt is a plausible contributor, not proof of the Android-side root cause.

Regression: the updated test_rc2_contract.py fails against unchanged RC2 at the native bonding assertion and passes with RC3 changes. test_rc2.c verifies fresh/replacement authorization, rejects wrong connection, no config page, paused OTA, unauthenticated/non-SC/non-bonding or reduced key size, and retains existing encrypted/authenticated GATT authorization on reconnect. The C host groups, mock-GATT browser and source contract checks passed locally. The independent splash CMake fixture was not rerun because CMake is unavailable in the local environment; the approved Actions build runs the full suite. These are policy/source tests, not real Bluetooth traffic. Real Android pairing dialog behavior and NVS bond persistence require hardware.

Use the existing canonical RC2 web page and approved RC3 app binary; record build commit and checksum. Test parked, using stable power. No browser packet changes.

| Test | Pass criterion |
| --- | --- |
| First pairing after OTA | Existing gauge settings retained. Forget MicroSquirt Dash in Android Bluetooth settings if previous pairing state is stale. Open page 4, connect via Chrome, enter displayed passkey once; read and save a benign setting. |
| Repeated reconnect | Disconnect/reconnect 15 times, including closing/reopening the Chrome tab; each connection succeeds without another passkey prompt. Browser device selection is fine. |
| Trusted phone and power | Restart Android Bluetooth, restart phone, and cold-boot dash at least five times. Reconnect from pages 1 and 2; no passkey or setup-page requirement, settings readable. |
| Unknown phone | From pages 1–3, attempt connection using a second unpaired phone; no passkey displayed and no configuration access. On page 4, wrong passkey must not authorize access; correct passkey allows configuration. Original phone can reconnect without a passkey after disconnecting second phone. |
| Stale pairing | Forget the dash on a previously bonded phone, then try page 1 (no authorization/new overlay), then page 4 (fresh passkey). Check original settings and other phone's bond are retained. If Android holds a stale key, clear it once using Android settings. |
| Full store | If four phones are available, enroll them one at a time. Verify bounded store behavior, no unauthenticated access, existing settings intact; an evicted peer must pair on page 4 again. |
| Settings and OTA | Save a benign setting, verify Saved to flash, enter OTA using existing password, reinstall RC3 (or next approved candidate with unchanged security configuration). Reconnect after reboot without PIN and confirm settings. Check serial log for NVS, BLE and display allocation errors; no PINs/keys in logs. |

Repeat affected RC2 regression tests (single controller, grouped save, OTA, cold boot and gauge-page navigation). No final V6.3 release until approved target build and hardware checks pass.


## V6.3 stable acceptance — 2026-12-30

The owner reported **all delivered RC3 hardware acceptance checklist items passed successfully** and explicitly approved the V6.3 release. The delivered candidate was built in [Actions run 52881046374](https://github.com/SlickBro26/slickbro26.github.io/actions/runs/52881046374) from commit `0402bb55b07ffd3d055561638f926aedb4f2450c` using ESP-IDF v6.1 for ESP32-S3. The artifact's archive digest, binary SHA-256 and build provenance were verified before delivery; the owner did not supply an independent device-flash hash or detailed serial logs. The stable release uses this exact binary, not a rebuild.

- Build and all default host regressions (including the splash CMake fixture), dependency lock, ESP image metadata and OTA slot capacity checks: passed. No compiler warning lines found in the build log.
- Owner-reported delivered hardware checklist: first pairing, repeated reconnection (15 attempts requested), phone/Chrome/Bluetooth restart, gauge power cycles (5 requested), pages 1 and 2, security and second-device pairing checks, saved settings, OTA reinstall and bond/settings/password retention, cold boot, normal gauge operation and no new freezes/errors passed.
- Extended bench-only conditions not specifically documented in the delivered checklist (four-device eviction test, physical power-cut fault injection, measured NVS wear/space, detailed timeout/fault sequences, automotive environmental/EMC and independent security qualification) are not claimed as tested. Preserve their regression coverage and pending bench checks.
- Artifact: `megasquirt_amoled_dash_v6.3.bin`, 2,394,096 bytes. SHA-256: `e9a4b91bf6f8f4d4114ea2a14c3e4cdf6ed6ed4c9545ed0e8986933e8d9496c2`.
- Stable release: [V6.3](https://github.com/SlickBro26/slickbro26.github.io/releases/tag/v6.3); previous V6.2 remains available. Candidate tags/releases are not created. Subsequent documentation updates do not alter the accepted firmware or web implementation.

## V6.4 development acceptance

Host checks: existing C test groups plus exhaustive 6 × 4^6 page combinations, stable slot mapping, range/packet validation, retained extra slot records, retry/latest-save behavior, grouped gauge/alarms, and original slot record sizes; Node mock GATT checks sparse IDs, hidden drafts, max pages, optional layout characteristic and legacy fallback. Source contracts verify new characteristic remains protected. Mobile Chromium integration test extended, but local launch failed (Chromium executable missing); existing CMake splash fixture could not run (CMake absent). No ESP-IDF build or physical result is claimed.

Additional direction and preview regression tests pass: all 24 NVS direction bytes, independent/hidden settings, invalid packets, retry/latest value, lower-arc reverse mapping, frozen decoder values (legacy, expanded, custom, derived, stale and simulated), all three BLE blocks, browser arc paths, bar widths and origins, units/precision, missing/legacy values and reconnection. The phone-size Playwright suite was extended but Chromium launch is blocked (wrapper exists, binary missing). Existing splash CMake fixture remains blocked by missing CMake. Actual firmware/GATT/hardware validation remains pending.

### V6.4-rc.1 build record — 2026-12-31

The owner approved an RC1 development build. [Actions run 52910388882](https://github.com/SlickBro26/slickbro26.github.io/actions/runs/52910388882) compiled exact source commit `d14ebbf29b9d60470bc7fbb242d883c7bb8d5732` on branch [v6.4-rc.1](https://github.com/SlickBro26/slickbro26.github.io/tree/v6.4-rc.1), with candidate label rc.1 and firmware version 6.4. All default host regression groups, including the CMake splash fixture, passed. ESP-IDF v6.1 ESP32-S3 target compilation, pinned dependency check, ESP image metadata and 6 MiB OTA slot capacity passed. No project-source compiler warnings found; GitHub Actions emitted Node.js runtime deprecation warnings (checkout/upload actions).

- Application binary: 2,566,400 bytes (59% slot free).
- Application SHA-256: `8876bb6e144a43169e92a991e88a7a44879a094943d74e306d94dd992ec7f3b8`.
- Artifact archive SHA-256: `e0bf0e4bb8cb68b7f8db2f07445141186eef04d22512433357245caa1090932e`.
- [Build artifact](https://github.com/SlickBro26/slickbro26.github.io/actions/runs/52910388882/artifacts/18307996705): archive digest independently matched GitHub metadata; extracted binary matched SHA256SUMS.txt and build-info provenance. Standalone OTA bin delivered without recompiling or creating a release.
- The optional mobile Chromium test was not part of the default workflow; actual display, phone BLE, memory and NVS headroom have not passed hardware acceptance. The owner subsequently reported failed OTA startup (see below). V6.3 remains the stable baseline.

Before an approved release, complete these tests parked on stable power:

| Test | Required result |
| --- | --- |
| Upgrade from accepted V6.3 via OTA | Default stays two mirrored arcs + four bars, original six settings, palette, font levels, custom CAN mapping, OTA password and bonds retained. No white flash. |
| Layout change live | Select 1, 2, 3, 4 gauges on each of six pages, save. Verify placement, values, range/fill, CAN status, correct units, long titles, precision, all font levels. Two/four layouts visually match stable. |
| Three-gauge perimeter | Select the three-gauge layout. All arcs follow one 420px circle, with equal line thickness and equal gaps at 3, 6, and 9 o’clock; no small nested circles. Top, lower-left and lower-right fill left to right independently. Check 0%, midrange, 100%, long names, all font levels, unit placement, and unobstructed CAN status. |
| Per-gauge fill direction | For each template and position set left/right, verify 0%, midrange and 100% (including empty right-filled bars), switch direction without changing value, swipe pages with differing directions but the same template. Save, hide/re-enable and reboot; direction stays with the slot, not channel or template. Legacy upgrade defaults left. |
| CAN snapshot preview | While parked with known readings, connect in Bluetooth browser; compare to TunerStudio/native gauge readings at connection. Change ECU values while connected; preview stays frozen. Select different channel including custom fuel/oil and duty; change units, precision, range and direction; verify the correct bar or arc geometry and fill. Disconnect and reconnect with CAN interrupted: -- and no filled portion; reconnect after restoration and verify new values. Verify all 130 channels including block boundaries and final channel, old bonded Android phone discovers 1c/1d, no stalls or pairing regressions. |
| Maximum navigation | Set six pages of four (24 gauges); swipe both directions through eight logical pages, including adjacent identical templates. No leftover values, tearing, lag, accidental AUX toggle or freeze. Verify double-tap only on all gauge pages. |
| Hide and restore | Configure unique high-ID gauge settings, reduce layout count and page count, reboot, restore. All hidden saved channels, thresholds, RGB, names, precision, placement, smoothing and extra page font levels return; hidden runtime restarts cleanly. |
| Pairing and OTA | Old bonded phone reconnects after upgrade; new phone only gets passkey on trailing Configuration page at any count. Verify dynamic page count, authenticated writes, save acknowledgement and OTA recovery. Test browser legacy fallback on V6.3 separately. |
| Stale CAN and alarms | Interrupt/restart CAN; every enabled gauge displays -- when its source is stale. Raw alarm timing and smoothing remain independent when swiping. |
| NVS and memory | Configure all 24 slots, all colors, custom CAN maps, three bonds, and long names; repeated save/reboot/OTA. Check NVS free entries, internal heap/DMA and serial errors. Verify legacy recovery journal has adequate headroom and save confirmation never falsely succeeds. |
| Rollback | After a verified save only, roll back to V6.3 and check legacy six slots and bonds. Restore V6.4 and check hidden extra records remain. |

The owner approved replacing the canonical Bluetooth webpage for RC1 testing on 2026-12-31. [Website-only commit 68aab8c](https://github.com/SlickBro26/slickbro26.github.io/commit/68aab8c19e7701ba736e5d9f5222926eca81a52d) copied the exact RC1 frontend to both web paths on main, updating only related documentation; [Pages deployment](https://github.com/SlickBro26/slickbro26.github.io/actions/runs/52912042574) passed and the live disconnected page displayed the new CAN snapshot preview. Actual phone BLE interaction remains pending. Do not publish stable V6.4 or subsequent frontend versions without owner approval.


### V6.4 RC1 OTA startup failure — 2026-12-31

**FAIL — owner hardware report:** OTA upload completed, the dash showed the splash once, went black and then booted V6.3. The Bluetooth page reported V6.3 and did not expose layout editing. No serial log or independent check of the flashed checksum has been supplied. This is consistent with the existing bootloader rollback protecting the accepted image; it does not establish whether the candidate crashed, failed the display lock/transition, or could not confirm itself. RC1 is not approved for release.

Code inspection: `app_main` calls `wifi_ota_confirm_running_image()` only after `dash_ui_create()` and `dash_ui_finish_splash()` succeed. RC1 adds `render_active_gauges()` before loading the first real screen, plus two additional prebuilt LVGL templates and expanded gauge state. These are diagnostic leads, not established causes. The BLE page intentionally hides unavailable V6.4-only characteristics when V6.3 is running. Do not disable rollback, erase NVS/bonds, or force early image confirmation.

Reproduction / acceptance gate for the fix:
- Start with accepted V6.3, already saved settings and a trusted phone. On stable bench power or with the vehicle parked, attach a serial monitor before uploading the exact candidate application binary via OTA. Do not flash over the stable slot or change the partition table. Capture the complete boot log including reset reason, panic/backtrace, allocation/lock errors and OTA image state/confirmation through recovery; redact any credentials.
- Reproduce RC1 once if needed to diagnose. Do not repeatedly upload a failing candidate or erase settings.
- After the targeted fix and an approved RC2 build, repeat the upgrade with the same settings. Require successful splash-to-gauge transition, explicit image confirmation, BLE reporting V6.4 with layout controls, no unexpected restart, and five successful power cycles with settings and bonds retained.
- Exercise CAN connected and disconnected and each first-page layout, with normal and night brightness. Check internal heap/largest DMA block and task stack headroom if instrumented; no allocation, lock or watchdog errors.
- Keep existing OTA rollback enabled; verify recovery separately on a dedicated bench with a deliberately failed candidate, not on a running vehicle. Add a regression test for the actual cause when identified (host/source checks can cover testable logic, but cannot recreate LCD DMA or ESP32 bootloader execution). No tests of a fix have been run yet.


### Remote diagnostic reader report — 2026-12-31
The owner supplied an actual OTA-downloaded diagnostic report showing running firmware 6.3 (diagnostic enabled), NVS diagnostic storage available, current checkpoint normal operation, recovery reset reason 3, and no recorded failure. That verifies the reader endpoint and current firmware; it does not verify intentional panic capture or all other checklist items. USB is inaccessible with the gauge glued into the dash vent. Supersede the serial-capture procedure with [remote diagnostic reproduction](REMOTE_DIAGNOSTICS.md). Do not reinstall uninstrumented RC1. Build the instrumented candidate only after explicit owner approval, then inspect its report and add the actual fix/regression test on v6.4.

### V6.4 diagnostic reproduction and proposed RC2 — 2026-12-31

**Diagnostic reproduction PASS / V6.4 startup FAIL.** Installed dash captured a matching-ELF LoadProhibited backtrace in software arc radius masking, with pending OTA set, then recovered to V6.3 diagnostic. See [crash analysis](REMOTE_DIAGNOSTICS.md#crash-analysis-and-rc2-remediation). USB inaccessible; use Download Diagnostics over the protected OTA AP for RC2 as well.

Regression: actual LVGL cache/circle calculation excerpts fail the original under both injected allocation failures, pass after invalidation, verify a subsequent successful radius lookup and unchanged normal hits. PSRAM extension failure/retry/idempotence and startup ordering source tests pass. All other local compiled C/Node/Python suites pass before the final splash CMake fixture (not run locally; executable absent). The actual ESP-IDF CMake integration and target are not yet built.

RC2 hardware gate (only after explicit build approval):
- [ ] Install checksum-verified RC2 app binary over V6.3 diagnostic with existing saved settings, stable parked power; do not erase NVS or change partitions. Confirm splash exits to live gauges and BLE identifies 6.4.
- [ ] Download report even after a successful boot; a historical recovered diagnostic.1 ELF record is expected if retained. If rollback or new panic occurs, keep power on and download once; do not reinstall broken RC1.
- [ ] Five cold/warm power cycles; no white flash, black-screen reboot or repeated rollback; preserve bonds and settings. Run all four first-page layouts, including both arc directions, 0/100% endpoints, warning colors, max font and both brightness profiles. No skipped arc backgrounds, corrupted arcs, tearing or freeze.
- [ ] Run maximum six-page/24-gauge navigation and save/OTA checks in the V6.4 acceptance table above. Ensure on-demand Wi-Fi OTA still uploads reliably; CAN interruption and resume behave normally.
- [ ] Extended parked operation; check for new panic or allocation failures via report, and test known good OTA upgrade/rollback on bench where feasible. Actual allocation-failure injection is host-only; full LCD DMA behavior requires hardware. Do not induce a crash in the installed truck.

## V6.4-rc.3 hardware gate — display freeze / memory / BLE discovery

RC2 hardware acceptance failed: white after OTA, power cycle recovered; subsequent OTA cancel warm reboot successful; screen froze during swipe but Bluetooth remained accessible. Historical diagnostic.1 panic was unchanged; no new RC2 stack frames. RC3 must pass the following parked tests before stable release. Host tests cover cache mask/eviction policy (including 10,000 transitions), active runtime/source lifetime invariants, diagnostic serialization/stale sample under simulated stalled LVGL, preference bridge, direct/legacy browser operations, prior mask fault injection/OTA, and NVS persistence. They do not simulate the panel/DMA/real NimBLE hardware; exact leak and latency measurements require hardware.

- [ ] Verify exact build label V6.4-rc.3 and ELF via Diagnostics on the existing bonded Android phone without forgetting its bond. Page layout/fill/snapshot controls work and existing settings remain. Reconnect, verify bond and persistence after OTA, warm and cold boots (five of each).
- [ ] Before flashing, record boot identity and OTA checksum; OTA from known working image, observe correct splash and first gauge refresh. Cancel an OTA without uploading; verify warm restart. If rollback or stuck white screen occurs, stop and download diagnostics from whichever firmware remains responsive.
- [ ] Open Diagnostics, record baseline LVGL used/free/largest and internal DMA+PSRAM. Swipe through default two/four, I/O, config while monitoring, then configure six pages covering all layouts, including adjacent identical layouts. Repeat 50 full cycles in each direction and 20 rapid swipes. Verify no half-render freezes, tearing, accidental I/O actions; count <=2 cached templates, load/refresh counts converge after swipes stop, sample age stays fresh (approximately 1 s). Compare settled pool usage for same screen pair, not arbitrary differing layouts. Largest free blocks must not trend toward exhaustion. Record values; no claim of a measured reduction before this test.
- [ ] Test 1–6 pages, every layout/direction, hidden gauge settings restored including all alarm setpoints/colors, smoothing, conditions/delay/hysteresis and font/brightness. On re-entry raw reading seeds smoothing; alarm delay starts anew, inactive alarm evaluation intentionally stops. Conditional engine startup grace still follows fresh RPM.
- [ ] Repeatedly enter/leave config after opening/closing dropdowns and font overlay; switch layouts over BLE while on each page including shrink/remap, check simulated I/O state persists after eviction and no stale pointers or clicks. Save and reload all settings, reconnect and power cycle.
- [ ] While frozen, if Bluetooth remains connected, open Diagnostics (or refresh) and Download diagnostic snapshot BEFORE power cycling. Report request/load/refresh counts, sample age, cache and heap values. No need to deliberately provoke faults on the road.
- [ ] Verify OTA report includes current build/ELF and clearly historical trace; OS reset reason, ABI and protected endpoint unchanged. Verify upgrade/rollback compatibility with stable V6.3, normal BLE reconnection and no lost NVS settings. Do not erase NVS or force image confirmation.

## V6.4-rc.3 owner hardware acceptance — 2027-01-01

Owner reported PASS for every item in the **18-item delivered checklist** for V6.4-rc.3 (source `218496cd8c8e091b7a4822f6f4eb2755b32053a7`, [build 53070787683](https://github.com/SlickBro26/slickbro26.github.io/actions/runs/53070787683), previously verified delivered binary SHA-256 `969ec246e20fa20f54f6b69702dc8d303b4899c07e6d5e86fa9cc135b6723c32`). No independent device-flash hash, memory byte samples or timings supplied. The broader engineering gate above includes additional fault/bench conditions not separately reported; do not infer those were run.

| Group | Owner-reported PASS |
| --- | --- |
| Startup and Bluetooth (5/5) | OTA installation and normal reboot without white screen; correct splash then functioning gauges; existing bond reconnect without passkey; webpage identifies V6.4-rc.3; Display → Pages supports count/layout configuration. |
| Rendering and memory (6/6) | Valid internal RAM/PSRAM/LVGL readings; <=2 cached screen templates; 50 swipes through default pages in each direction with no freeze; six gauge pages covering all four layouts; adjacent identical layouts and rapid swipes; no continuing available-memory decline on same page pair. |
| Functionality and reliability (7/7) | Gauge values match TunerStudio; alarm settings, smoothing, custom names and units after revisiting; no accidental I/O activation on swipe; day/night double-tap; config/dropdowns/font controls after eviction; settings retained after power cycle; OTA cancellation performs normal warm reboot. |

**RC3 tested baseline restored; no V6.4 final release authorized.** Owner requested font sizes shifted up two positions next (RC4).

## V6.4-rc.4 font regression and hardware gate

This section covers the typography portion of RC4; the closeout configuration tests follow below. Font indices and legacy/extra-page persistence unchanged. New scale test fails on RC3 at Small target equality and passes on RC4. Generated flash bitmap coverage and offsets, line-height fit, bar text/track clearance, RC4 versus RC3 browser preview/slot mapping and full host suites pass. The generated font translation unit also compiles with -Wall -Wextra -Werror against the exact LVGL v9.6.1 public font-header declarations (minimal host dependency stubs); this is not a target compile. No approved target build or real-device RC4 test yet.

After owner-approved build, test parked:
- [ ] OTA from RC3; verify saved font selections on all pages (including hidden ones), other settings and trusted bond retained. Verify correct RC4 build label; cold/warm startup and OTA cancel work.
- [ ] Set each of the four sizes on all four gauge templates. Short readings should increase through the presets (including 34/48/64 px nominal maxima respectively for bars, dual/triple arcs and single arc). Check long names, negative numbers, 0–3 decimals, trailing zeros, below/beside/no units, °F/°C/% and stale --; no overlapping text or clipping in ordinary configured ranges. Long strings and constrained controls may use smaller fitted fonts.
- [ ] Inspect four bars: aligned 310x13px tracks below enlarged text with unchanged pitch, no overlap with optional units or footer. Check both halves of dual layout and the three perimeter sweeps, all directions and warning colors.
- [ ] Change independent font levels for six gauge pages, I/O and config over Bluetooth; compare each preview with physical geometry and approximate text size. Check config font overlay, long dropdown options, plus/minus and reset; confirm SAVE/reload/power cycle and hide/restore retain levels.
- [ ] Compare settled Diagnostics memory before/after 50 cycles and rapid swipes at highest font sizes and on adjacent identical templates. Cache <=2, no new freeze/tearing or continuing memory loss; test first-boot rendering and OTA cancellation. Download live snapshot before power cycle if fault occurs.

## V6.4-rc.4 configuration closeout hardware gate

Host tests: shared channel profile migration (visible-first precedence, hidden fallback), position isolation, direct and grouped writes, unused profile reboot, failed-save retry, startup dwell/fallback, profile codec validation. Mock-GATT browser-script tests exercise actual shipped JS, including a 130-channel/24-position backup round trip, per-position names/placement, invalid profile zero writes, startup records and diagnostics decode. Mobile Chromium test was updated but could not launch in the development environment (missing browser executable). Not target-compiled or hardware-accepted.

Perform parked, with trusted phone, backup existing settings manually if needed:
- [ ] OTA from RC3; verify firmware label, splash, trusted phone bond and OTA password remain unchanged. Duplicate a channel across two visible positions with different prior settings before upgrading; first visible page/position wins for shared properties, name, fill and unit placement stay independent. Hidden page assignments/fonts retained.
- [ ] Edit Boost once (range, normal/warning/danger colors, precision, smoothing, native/alternate unit, both alarm conditions, delay/hysteresis). Verify all uses share changes after navigation; raw alarm decisions remain independent of smoothing. Verify Boost and MAP are independent channels.
- [ ] Replace every Boost position with another channel; power-cycle; reassociate Boost on a previously unused slot; all Boost settings return. Local configuration screen edits synchronize to other occurrences and the web UI on reload. Per-position name, placement and direction remain independent.
- [ ] System menu contains Pages, Security & Backup, Diagnostics (in that order) even disconnected. Unsupported settings are disabled rather than hidden. Verify OTA password editing and independent backup/restore buttons coexist on the second subtab; on disconnect the gauge position selector is empty and disabled, with only a connect reminder, until reconnection supplies the actual layout. Verify all four main tabs and each subtab on Android.
- [ ] Set fixed gauge page 3, reboot; verify page 3. Select last viewed, visit page 2 for at least ten seconds, reboot; verify page 2. Swipe rapidly and visit I/O/config; confirm these do not replace the last saved gauge page. Remove saved page and reboot; page 1 fallback.
- [ ] Export JSON, change palette (add one preset), brightness, fonts, CAN mapping, names, unused profile, page count/layout and slots; restore backup, verify all settings including hidden positions, palette count and unused profiles after power cycle. Download again and compare all configuration records (timestamp and remembered last page may vary). Verify OTA password and bond unchanged.
- [ ] Corrupt a copy of a backup (change a range float to NaN or precision byte to 9), try restore; verify no configuration writes. Interrupt a restore only in a controlled parked test; verify partial-restore warning, reconnect, retry and confirm saved; no guarantee of a whole-file transaction.
- [ ] Diagnostics: compare memory with RC3 and previous stability tests at all six pages; check cache <=2, low-water marks <= current free where meaningful, valid NVS entries and app/slot sizes, save error counter, download snapshot. Record internal/DMA/PSRAM heap and NVS free-entry readings before/after profile and backup changes. Verify no display stalls or white flash and OTA cancel still succeeds.
- [ ] Test flash save status after multiple channel profile edits and backup restore. Verify no persistent retry and sufficient NVS space for subsequent config edits/OTA. Physical full-NVS and power-cut stress require a bench unit; do not intentionally fill the installed truck dash. Repeat all RC3 hardware gates and earlier RC4 fonts checks.

## RC4 webpage-only cleanup — 2027-01-01

New Node regression reproduces the disconnected legacy list (six entries instead of zero on the original RC4 page), then passes with empty/disabled positions, hidden editor, connect reminder and three System subtabs. Full Node mock-GATT web suite passes, including legacy connected layout, dynamic page changes, password controls and configuration backup/restore. Mobile browser assertions were expanded but local Chromium could not launch (browser executable missing). Physical BLE validation remains outstanding. No firmware changes or target build required.
