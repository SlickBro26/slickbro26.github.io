# V10 - Instant page switching

- Removed the 110 ms LVGL slide animation. Left/right gestures now load pages immediately with `lv_scr_load()`.
- Skips redundant page loads.
- Retains V9 splash, BLE configuration, Wi-Fi OTA, and remote I/O swipe-cancellation logic.
- No CAN support added yet.
- Not compiled or hardware tested in this environment.
