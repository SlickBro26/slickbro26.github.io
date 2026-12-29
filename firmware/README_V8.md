# V8 splash + swipe safety

- Splash image displayed for ~1.5 s after panel initialization. Firmware/bootloader before panel init cannot draw; earliest white flash may remain.
- Remote I/O buttons require a stationary tap. Touch displacement >18 px suppresses toggling.
- Existing BLE configuration and on-demand Wi-Fi OTA preserved.
- Generated RGB565 splash data is embedded in flash, not allocated as a framebuffer in RAM.
- Test swipe from AUX buttons and ordinary tap behavior before attaching real outputs.
