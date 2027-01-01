"""Source-level integration guardrails; hardware calls are bench-tested separately."""
from pathlib import Path
import re

root = Path(__file__).resolve().parents[1]
source = lambda name: (root / "main" / name).read_text()
ble = source("ble_config.c")
assert len(re.findall(r"\.access_cb=\w+_guard,\.flags=SEC_", ble)) == 12
assert "layout_uuid.u,.access_cb=layout_guard,.flags=SEC_READ|SEC_WRITE" in ble
for name in ("fill","snapshot"):
    assert f"{name}_uuid.u,.access_cb={name}_guard,.flags=SEC_READ|SEC_WRITE" in ble
assert "ecu_data_snapshot(&data" in ble and "dash_preview_capture(&connection_preview,&data)" in ble
assert "bool fill=dash_fill_save_pending();" in source("settings_sync.c")
assert "lv_bar_set_mode(bars[i], LV_BAR_MODE_RANGE)" in source("dash_ui.c")
assert "dash_fill_arc_reverse(view,i,fill)" in source("dash_ui.c")
assert "direction_changed || pct!=bar_pct_cache[i]" in source("dash_ui.c")
assert "desc.sec_state.encrypted,desc.sec_state.authenticated" in ble
assert "BLE_GATT_CHR_F_READ_AUTHEN" in ble and "BLE_GATT_CHR_F_WRITE_AUTHEN" in ble
assert "BLE_SM_IOACT_DISP" in ble and "atomic_load(&pairing_allowed)" in ble
assert "ble_sm_inject_io" in ble and "ESP_LOGI(TAG,io.passkey" not in ble
assert "save_task(" not in ble
sdk = (root / "sdkconfig.defaults").read_text()
assert "CONFIG_BT_NIMBLE_SM_SC=y" in sdk and "# CONFIG_BT_NIMBLE_SM_LEGACY is not set" in sdk
# RC3 regression: RC2 explicitly disabled bonding and forgot authenticated peers.
assert "ble_hs_cfg.sm_bonding=1;" in ble, "native BLE bonding must be enabled"
assert "CONFIG_BT_NIMBLE_NVS_PERSIST=y" in sdk, "bond keys must survive a restart"
assert "CONFIG_BT_NIMBLE_MAX_BONDS=3" in sdk
assert "# CONFIG_BT_NIMBLE_HANDLE_REPEAT_PAIRING_DELETION is not set" in sdk
assert "ble_hs_cfg.sm_mitm=1;" in ble and "ble_hs_cfg.sm_sc=1;" in ble
assert "ble_hs_cfg.sm_our_key_dist=BLE_SM_PAIR_KEY_DIST_ENC|BLE_SM_PAIR_KEY_DIST_ID;" in ble
assert "ble_hs_cfg.sm_their_key_dist=BLE_SM_PAIR_KEY_DIST_ENC|BLE_SM_PAIR_KEY_DIST_ID;" in ble
assert "ble_hs_cfg.store_status_cb=ble_store_util_status_rr;" in ble
assert ble.index("ble_store_config_init();") < ble.index("nimble_port_freertos_init(host_task);")
connect = ble.split("case BLE_GAP_EVENT_CONNECT:")[1].split("case BLE_GAP_EVENT_DISCONNECT:")[0]
assert connect.index("ble_session_pairing_allowed(") < connect.index("ble_gap_security_initiate(")
repeat = ble.split("case BLE_GAP_EVENT_REPEAT_PAIRING:")[1].split("case BLE_GAP_EVENT_PASSKEY_ACTION:")[0]
assert repeat.index("ble_session_replace_bond_allowed(") < repeat.index("return BLE_GAP_REPEAT_PAIRING_IGNORE;") < repeat.index("ble_store_util_delete_peer(&desc.peer_id_addr)") < repeat.index("return BLE_GAP_REPEAT_PAIRING_RETRY;")
passkey = ble.split("case BLE_GAP_EVENT_PASSKEY_ACTION:")[1].split("case BLE_GAP_EVENT_ENC_CHANGE:")[0]
assert passkey.index("ble_session_pairing_allowed(") < passkey.index("ble_sm_inject_io(")
assert "ble_store_clear" not in ble and "nvs_flash_erase" not in ble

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

# V6.4 integration: logical navigation, template bank, and pairing must share the same page model.
ui_all=source("dash_ui.c")
assert "screens[DASH_VIEW_COUNT]" in ui_all
assert "dash_layout_next(&layout" in ui_all
assert "dash_layout_slot((unsigned)active_screen,i)" in ui_all
assert "ble_config_allow_pairing(active_view()==DASH_VIEW_CONFIG)" in ui_all
assert "if(active_screen>=layout.count || splash_visible || pending_page>=0)return" in ui_all
assert "lv_scr_load(screens[active_screen])" not in ui_all
assert "lv_scr_load_anim" not in ui_all
assert "bool layout=dash_layout_save_pending();" in source("settings_sync.c")

# Three-gauge refinement: all tracks are portions of the SAME perimeter circle,
# with equal 20-degree gaps centered at the left, bottom, and right cuts.
triple = ui_all.split("static void build_triple(void) {", 1)[1].split("\n}\n", 1)[0]
segments = re.findall(
    r"triple\[(\d)\]\.arc\s*=\s*make_arc\(s,\s*(\d+),\s*(\d+),\s*(\d+),\s*(\d+),\s*(\d+),\s*C_CYAN\)",
    triple,
)
assert [tuple(map(int, segment)) for segment in segments] == [
    (0, 23, 23, 420, 190, 350),
    (1, 23, 23, 420, 100, 170),
    (2, 23, 23, 420, 10, 80),
], "three-gauge layout must use one shared perimeter with 160/70/70 degree sweeps"
assert "make_sweep(" not in triple
assert "lv_arc_set_mode(triple[i].arc,LV_ARC_MODE_REVERSE);" in triple
assert "lv_arc_set_value(triple[i].arc,0);" in triple
print("V6.4 three-gauge shared perimeter geometry contract passed.")
