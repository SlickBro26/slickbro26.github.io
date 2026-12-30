"""Source-level integration guardrails; hardware calls are bench-tested separately."""
from pathlib import Path
import re

root = Path(__file__).resolve().parents[1]
source = lambda name: (root / "main" / name).read_text()
ble = source("ble_config.c")
assert len(re.findall(r"\.access_cb=\w+_guard,\.flags=SEC_", ble)) == 9
assert "desc.sec_state.encrypted,desc.sec_state.authenticated" in ble
assert "BLE_GATT_CHR_F_READ_AUTHEN" in ble and "BLE_GATT_CHR_F_WRITE_AUTHEN" in ble
assert "BLE_SM_IOACT_DISP" in ble and "atomic_load(&pairing_allowed)" in ble
assert "ble_sm_inject_io" in ble and "ESP_LOGI(TAG,io.passkey" not in ble
assert "save_task(" not in ble
sdk = (root / "sdkconfig.defaults").read_text()
assert "CONFIG_BT_NIMBLE_SM_SC=y" in sdk and "# CONFIG_BT_NIMBLE_SM_LEGACY is not set" in sdk
ota = source("wifi_ota.c")
assert "ChangeDash2026!" not in ota
assert "ota_upload_expired(start,progress,now_ms())" in ota
assert "esp_ota_abort(handle)" in ota and "xTaskCreate(" not in ota
assert '.uri = "/reboot", .method = HTTP_POST' in ota
assert 'httpd_req_get_hdr_value_str(req,"X-Dash-OTA"' in ota
assert "atomic_compare_exchange_strong(&ota_state" in ota
ui = source("dash_ui.c").split("esp_err_t dash_ui_suspend_for_ota(void)")[1].split("static void unit_changed")[0]
assert ui.index("if(err!=ESP_OK)return err") < ui.index("lv_refr_now(display)") < ui.index("bsp_display_brightness_set(0)") < ui.index("lv_timer_pause(refresh_timer)")
app = source("app_main.c")
assert app.index("ready=dash_ui_finish_splash()") < app.index("wifi_ota_confirm_running_image()")
assert app.index("ble_config_pause(true)") < app.index("ota_handoff(save_for_ota,blank_for_ota,start_ota_wifi)")
assert "OTA_HANDOFF_WIFI_FAILED" in app and "wifi_ota_should_restart()" in app
assert "settings_save_pending();" in app and "ecu_custom_save();" not in ble
assert (root / "web/index.html").read_bytes() == (root.parent / "index.html").read_bytes()
workflow = (root.parent / ".github/workflows/build-firmware.yml").read_text()
assert "workflow_dispatch:" in workflow and not re.search(r"^  (push|pull_request):",workflow,re.M)
assert "git diff --exit-code -- firmware/dependencies.lock" in workflow
assert "version: 9.6.1" in (root / "dependencies.lock").read_text()
release = (root.parent / ".github/scripts/publish-firmware-release.sh").read_text()
assert '[[ "$tag" == "v$version" ]]' in release and "--prerelease" not in release
print("RC2 source contract checks passed (not a target or hardware test).")
