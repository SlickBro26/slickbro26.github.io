# V9 splash fix
- Full 466x466 RGB565 splash image embedded in application flash.
- Removed LVGL splash timer; app_main switches to the main gauges after 1500 ms.
- LVGL screen creation and transition protected with BSP display lock.
- Existing BLE configuration and on-demand Wi-Fi OTA retained.
- CO5300 3Ah message is a panel-init warning, not a crash.
- The LV_USE_GESTURE_RECOGNITION warning concerns advanced gesture recognition; test page swipes separately.
- This code has not been compiled or hardware tested here.
