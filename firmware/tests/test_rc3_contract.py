from pathlib import Path
root=Path(__file__).resolve().parents[1]
ui=(root/'main/dash_ui.c').read_text()
ble=(root/'main/ble_config.c').read_text()
web=(root/'web/index.html').read_text()
# RC2 eagerly built all six screens and rendered during the gesture callback.
gesture=ui.split('static void gesture_event(lv_event_t *e)')[1].split('/* Gauge pages')[0]
assert 'pending_page=' in gesture and 'lv_indev_wait_release(indev)' in gesture
for banned in ('lv_scr_load','lv_obj_delete','render_active_gauges','ensure_screen','apply_page_fonts'):
    assert banned not in gesture,banned
create=ui.split('esp_err_t dash_ui_create(void)')[1].split('void dash_ui_update(void)')[0]
assert 'ensure_screen(active_view())' in create and 'build_screen' not in create
evict=ui.split('static void forget_template(')[1].split('static bool ensure_screen(')[0]
assert evict.index('font_label_count=keep')<evict.index('lv_obj_delete')
assert 'screens[view]=NULL' in evict and 'status_label[view]=NULL' in evict
ensure=ui.split('static bool ensure_screen(dash_view_t view){')[1].split('static void refresh_active_status')[0]
assert ensure.index('forget_template(')<ensure.index('lv_obj_create(NULL)')
assert 'DASH_SCREEN_CACHE_LIMIT' in ensure
assert 'runtime[DASH_GAUGES_PER_PAGE]' in ui and 'runtime[GAUGE_SLOTS]' not in ui
activate=ui.split('static bool activate_page(')[1].split('static bool sync_navigation(')[0]
assert activate.index('ensure_screen(view)')<activate.index('layout=*next')
assert activate.index('memset(runtime,0')<activate.index('sample_active_gauges(')<activate.index('lv_scr_load')
assert 'lv_scr_load_anim' not in ui
assert 'LV_EVENT_REFR_READY' in ui and 'dash_health_refreshed()' in ui
assert 'dash_health_lock_timeout()' in ui
health=(root/'main/dash_health.c').read_text()
# Only the lock-owning display paths touch the LVGL monitor.
pack=health.split('void dash_health_pack(')[1].split('esp_err_t dash_health_report')[0]
assert 'lv_mem_monitor' not in pack and 'bsp_display_lock' not in pack
assert 'heap_caps_get_info' in health and 'dash_health_pack(health_packet)' in ble
assert 'case DASH_HEALTH_KIND:case PREF_SNAPSHOT_BRIDGE:return BLE_ATT_ERR_WRITE_NOT_PERMITTED;' in ble
assert ble.index('ble_gatts_add_svcs(services)')<ble.index('ble_svc_gatt_init();')<ble.index('nimble_port_freertos_init(host_task);')
assert 'ble_svc_gatt_changed(1,UINT16_MAX)' in ble
assert 'applyHealthBridge' in web and 'Version unverified' in web
assert 'lv_refr_now' in ui.split('bool dash_ui_finish_splash(void)')[1]
print('RC3 integration contracts: bounded lazy templates, deferred navigation, lock-independent telemetry, append-only GATT and compatibility bridge.')
