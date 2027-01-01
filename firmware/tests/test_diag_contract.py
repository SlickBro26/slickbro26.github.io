from pathlib import Path
root=Path(__file__).resolve().parents[1]
app=(root/'main/app_main.c').read_text()
ota=(root/'main/wifi_ota.c').read_text()
diag=(root/'main/dash_diag.c').read_text()
cmake=(root/'main/CMakeLists.txt').read_text()
assert app.index('dash_diag_init();') < app.index('ble_config_start();')
assert app.index('dash_diag_checkpoint(DASH_DIAG_SPLASH_EXIT') < app.index('ready=dash_ui_finish_splash()') < app.index('wifi_ota_confirm_running_image()') < app.index('dash_diag_finish();')
assert 'RTC_NOINIT_ATTR volatile dash_diag_record_t dash_diag_rtc_mailbox' in diag
panic=diag.split('void IRAM_ATTR __wrap_esp_panic_handler')[1].split('static const char *stage_name')[0]
for forbidden in ('nvs_', 'malloc(', 'esp_restart(', 'printf(', 'ESP_LOG', 'esp_flash', 'heap_caps', 'vTask'):
    assert forbidden not in panic, forbidden
assert '__real_esp_panic_handler(info);' in panic and '--wrap=esp_panic_handler' in cmake
assert 'r->depth<DASH_DIAG_FRAMES' in panic and 'esp_stack_ptr_is_sane(frame.sp)' in panic
handler=ota.split('static esp_err_t diagnostics_handler')[1].split('static esp_err_t upload_image')[0]
assert handler.index('authorized_request(req)')<handler.index('dash_diag_report(')
assert 'HTTP_POST, .handler = diagnostics_handler' in ota
assert 'Content-Disposition' in handler and 'no-store' in handler
assert 'Download Diagnostics' in ota
workflow=(root.parent/'.github/workflows/build-firmware.yml').read_text()
assert 'assert (addr,size)==(0x50000000,256)' in workflow
assert 'megasquirt_amoled_dash.elf' in workflow and 'diagnostic-abi.txt' in workflow
assert 'dash_layout_init();' in app
print('Diagnostic hook, confirmation order and OTA download source checks passed')
