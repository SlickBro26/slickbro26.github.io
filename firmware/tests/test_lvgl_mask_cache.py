"""Fault-inject both allocation failures into the actual pinned cache code.
The same test must reject the original and pass the generated patch.
"""
from pathlib import Path
import subprocess
import tempfile
import importlib.util
import sys
sys.dont_write_bytecode = True
root=Path(__file__).resolve().parents[1]
fixture=root/'tests/fixtures/lvgl_9_6_1_mask_cache.inc'
script=root/'cmake/patch_lvgl_mask.py'
original=fixture.read_text()
spec=importlib.util.spec_from_file_location('patch_lvgl_mask',script)
patch=importlib.util.module_from_spec(spec)
spec.loader.exec_module(patch)
assert patch.OLD in original
for invalid in (original.replace(patch.OLD,''), original+patch.OLD):
    try:
        patch.patch(invalid)
    except ValueError:
        pass
    else:
        raise AssertionError('accepted missing or duplicate patch anchor')
with tempfile.TemporaryDirectory() as td:
    tmp=Path(td)
    inc=tmp/'mask_cache.inc'
    exe=tmp/'test'
    for fixed in (False,True):
        if fixed:
            subprocess.run(['python3',str(script),str(fixture),str(inc)],check=True)
        else:
            inc.write_text(original)
        subprocess.run(['cc','-std=c11','-Wall','-Wextra','-Werror',
                        '-I',str(tmp),str(root/'tests/test_lvgl_mask_cache.c'),'-o',str(exe)],check=True)
        for fault in ('realloc','points'):
            result=subprocess.run([str(exe),fault],capture_output=True,text=True)
            assert result.returncode==(0 if fixed else 42),(fixed,fault,result.stderr)
            if not fixed:
                assert 'poisoned cache entry' in result.stderr
    assert fixture.read_text()==original
print('LVGL circle cache: original fails both injected allocations; generated patch retries safely; valid hits preserved.')
