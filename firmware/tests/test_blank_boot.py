"""Exercise the real CMake patch against a synthetic upstream BSP fixture.
This checks the source transformation, not panel timing or LCD transfers.
"""
from pathlib import Path
import subprocess
import tempfile

ROOT = Path(__file__).resolve().parents[1]
PATCH = ROOT / 'cmake/blank_boot.cmake'
FIXTURE = '''{0x51, (uint8_t[]){0xFF}, 1, 0}
{0x29, NULL, 0, 0}
esp_lcd_panel_disp_on_off(panel_handle, true);
bsp_display_brightness_set(100);
    return ESP_OK;
'''
with tempfile.TemporaryDirectory() as folder:
    root = Path(folder)
    original, generated, driver = (root / n for n in ('original.c', 'generated.c', 'run.cmake'))
    driver.write_text(f'include("{PATCH.as_posix()}")\n'
                      f'dash_generate_blank_boot_bsp("{original.as_posix()}" "{generated.as_posix()}")\n')
    def run(source):
        original.write_text(source)
        return subprocess.run(['cmake', '-P', str(driver)], capture_output=True, text=True)
    result = run(FIXTURE)
    assert result.returncode == 0, result.stderr
    patched = generated.read_text()
    assert original.read_text() == FIXTURE
    for anchor in ('{0x51, (uint8_t[]){0x00}, 1, 0}', '{0x28, NULL, 0, 0}',
                   'esp_lcd_panel_disp_on_off(panel_handle, false)',
                   'return bsp_display_brightness_set(0);'):
        assert patched.count(anchor) == 1, anchor
    assert '{0x29, NULL, 0, 0}' not in patched
    assert 'bsp_display_brightness_set(100)' not in patched
    assert patched.count('esp_lcd_panel_disp_on_off(panel_handle, true)') == 1
    assert patched.index('esp_err_t dash_bsp_display_reveal(void)') < patched.index('esp_lcd_panel_disp_on_off(panel_handle, true)')
    for anchor in FIXTURE.splitlines()[:3] + ['bsp_display_brightness_set(100);\n    return ESP_OK;']:
        missing = run(FIXTURE.replace(anchor, ''))
        assert missing.returncode != 0 and 'missing expected anchor' in missing.stderr, anchor
        duplicate = run(FIXTURE + anchor + '\n')
        assert duplicate.returncode != 0 and 'ambiguous upstream BSP anchor' in duplicate.stderr, anchor
print('Dark-start BSP patch: verified commands, unchanged upstream source, missing/duplicate anchor rejection.')
