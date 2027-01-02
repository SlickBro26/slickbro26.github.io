#!/usr/bin/env bash
set -euo pipefail
cd "$(dirname "$0")/.."
tmp=$(mktemp -d)
trap 'rm -rf "$tmp"' EXIT
cflags=(-std=c11 -Wall -Wextra -Werror -I main)
cc "${cflags[@]}" -I tests/font_stubs -I tests/stubs main/page_fonts.c tests/test_page_fonts.c -o "$tmp/test_page_fonts"
"$tmp/test_page_fonts"
cc "${cflags[@]}" -I tests/stubs main/ecu_data.c main/gauge_config.c main/custom_sensors.c tests/test_decode.c -lm -o "$tmp/test_decode"
"$tmp/test_decode"
cc "${cflags[@]}" -I tests/stubs main/ecu_data.c main/gauge_config.c tests/test_units.c -lm -o "$tmp/test_units"
"$tmp/test_units"
cc "${cflags[@]}" -I tests/prefs_stubs -I tests/stubs main/dash_preferences.c main/dash_layout.c main/gauge_config.c main/ecu_data.c tests/test_preferences.c -lm -o "$tmp/test_preferences"
"$tmp/test_preferences"
cc "${cflags[@]}" -I tests/rc2_stubs -I tests/stubs main/ecu_data.c main/custom_sensors.c main/gauge_config.c main/dash_preferences.c main/page_fonts.c main/dash_layout.c main/ota_credentials.c main/settings_sync.c main/ota_policy.c main/ble_session.c tests/test_rc2.c -lm -o "$tmp/test_rc2"
"$tmp/test_rc2"
cc "${cflags[@]}" -I tests/stubs main/dash_preferences.c main/dash_layout.c main/gauge_config.c main/ecu_data.c tests/test_padding.c -lm -o "$tmp/test_padding"
"$tmp/test_padding"
node tests/test_web.js
python3 tests/test_rc2_contract.py
cc "${cflags[@]}" main/dash_diag_record.c tests/test_diag.c -o "$tmp/test_diag"
"$tmp/test_diag"
python3 tests/test_diag_contract.py
python3 tests/test_lvgl_mask_cache.py
cc "${cflags[@]}" -I tests/lvgl_memory_stubs main/dash_lvgl_memory.c tests/test_lvgl_memory.c -o "$tmp/test_lvgl_memory"
"$tmp/test_lvgl_memory"
python3 tests/test_lvgl_startup_contract.py
python3 tests/test_blank_boot.py

cc "${cflags[@]}" main/dash_screen_cache.c tests/test_rc3_cache.c -o "$tmp/test_rc3_cache"
"$tmp/test_rc3_cache"
cc "${cflags[@]}" -O2 -Wformat-truncation=2 -DDASH_BUILD_SUFFIX='"-rc.3"' -I tests/health_stubs -I tests/stubs main/dash_health.c tests/test_rc3_health.c -o "$tmp/test_rc3_health"
"$tmp/test_rc3_health"
python3 tests/test_rc3_contract.py

python3 tests/test_rc4_fonts.py
cc "${cflags[@]}" -I tests/rc2_stubs -I tests/stubs main/dash_preferences.c main/dash_layout.c main/gauge_config.c main/ecu_data.c tests/test_channel_profiles.c -lm -o "$tmp/test_channel_profiles"
"$tmp/test_channel_profiles"
