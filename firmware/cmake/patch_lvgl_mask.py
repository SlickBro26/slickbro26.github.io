"""Backport a failure-path fix to the pinned LVGL 9.6.1 circle-mask cache.

Read managed source without modifying it. Refuse an absent or ambiguous anchor.
"""
from pathlib import Path
import sys

OLD = """    entry->radius = radius;

    lv_result_t res = circ_calc_aa4(entry, radius);
    if(res != LV_RESULT_OK) {
        entry = NULL;
        goto exit;
    }
"""
NEW = """    lv_result_t res = circ_calc_aa4(entry, radius);
    if(res != LV_RESULT_OK) {
        /* A failed realloc may leave old geometry; a failed point-buffer
         * allocation clears the mask pointers. Neither is a cache hit. */
        entry->radius = 0;
        entry = NULL;
        goto exit;
    }
"""

def patch(source: str) -> str:
    if source.count(OLD) != 1:
        raise ValueError("LVGL mask cache patch requires exactly one upstream failure-path anchor")
    return source.replace(OLD, NEW, 1)

if __name__ == "__main__":
    original, generated = (Path(p) for p in sys.argv[1:])
    result = patch(original.read_text())
    generated.parent.mkdir(parents=True, exist_ok=True)
    if not generated.exists() or generated.read_text() != result:
        generated.write_text(result)
