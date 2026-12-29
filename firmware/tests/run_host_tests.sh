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
cc "${cflags[@]}" -I tests/prefs_stubs -I tests/stubs main/dash_preferences.c main/gauge_config.c main/ecu_data.c tests/test_preferences.c -lm -o "$tmp/test_preferences"
"$tmp/test_preferences"
node tests/test_web.js
python3 tests/test_blank_boot.py
