"""Source checks for the boot/OTA ordering; physical display timing is separate."""
from pathlib import Path
root=Path(__file__).resolve().parents[1]
ui=(root/'main/dash_ui.c').read_text()
app=(root/'main/app_main.c').read_text()
create=ui.split('esp_err_t dash_ui_create(void)')[1].split('void dash_ui_update(void)')[0]
assert create.index('bsp_display_lock(')<create.index('dash_lvgl_extend_pool()')<create.index('splash_screen = lv_obj_create(NULL)')
failed=create.split('err = dash_lvgl_extend_pool();')[1].split('/* Full 466x466')[0]
assert 'bsp_display_unlock();' in failed and 'return err;' in failed
finish=ui.split('bool dash_ui_finish_splash(void)')[1].split('esp_err_t dash_ui_create(void)')[0]
assert finish.index('bsp_display_lock(')<finish.index('activate_page(')<finish.index('lv_refr_now(')<finish.rindex('bsp_display_unlock()')
assert app.index('ready=dash_ui_finish_splash()')<app.index('wifi_ota_confirm_running_image()')
assert 'dash_enable_lvgl_mask_cache_fix()' in (root/'CMakeLists.txt').read_text()
print('LVGL startup contract: pool before templates, fail-safe unlock and first refresh before OTA confirmation.')
