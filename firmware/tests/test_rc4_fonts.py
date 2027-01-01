"""RC4 font regressions: resource integrity, geometry, and preview contract."""
import re
from pathlib import Path

root = Path(__file__).resolve().parents[1]
main = root / "main"
ui = (main / "dash_ui.c").read_text()
web = (root / "web/index.html").read_text()
font = (main / "dash_fonts_large.c").read_text()
config = (main / "gauge_config.c").read_text()
# Actual built-in line heights verified from the delivered RC3 ELF.
heights = {12: 15, 14: 16, 16: 18, 18: 21, 20: 22, 22: 24, 24: 27,
           26: 29, 28: 30, 30: 33, 32: 35, 34: 38, 36: 40, 40: 44, 48: 52, 56: 58, 64: 66}
needed = set("0123456789-+. °C" + "".join(re.findall(r'\[\d+\]\s*=\s*\{"[^"]*","([^"]*)",', config)))
sizes = {14: [16, 18, 20, 22], 16: [18, 20, 22, 24], 20: [22, 26, 30, 34],
         28: [32, 36, 40, 48], 36: [40, 48, 56, 64]}
for px in (56, 64):
    assert f"{{{px},&dash_font_montserrat_{px}}}" in ui
    assert f"const lv_font_t dash_font_montserrat_{px}" in font
    bit_str = re.search(rf"font{px}_bitmap\[\] = \{{(.*?)\}};", font, re.S)[1]
    bitmap = bytes(int(x, 16) for x in re.findall(r"0x([0-9a-f]{2})", bit_str))
    glyph_str = re.search(rf"font{px}_glyphs\[\] = \{{(.*?)\}};", font, re.S)[1]
    rows = re.findall(r"\.bitmap_index=(\d+),\.adv_w=(\d+),\.box_w=(\d+),\.box_h=(\d+),\.ofs_x=(-?\d+),\.ofs_y=(-?\d+)", glyph_str)
    glyphs = [tuple(map(int, r)) for r in rows]
    start = int(re.search(rf"font{px}_cmap\[\] = \{{\s*\{{\.range_start=(\d+)", font)[1])
    chars = [chr(start + int(x)) for x in re.search(rf"font{px}_codepoints\[\] = \{{([^}}]*)\}}", font)[1].split(",")]
    assert chars == sorted(needed)
    assert len(glyphs) == len(chars) + 1 and glyphs[0] == (0, 0, 0, 0, 0, 0)
    lh, baseline = map(int, re.search(rf"dash_font_montserrat_{px} = \{{.*?\.line_height=(\d+),\.base_line=(\d+)", font, re.S).groups())
    assert lh == heights[px]
    end = 0
    for char, (offset, adv, w, h, x, y) in zip(chars, glyphs[1:]):
        assert 0 < adv < 4096 and offset == end and offset < 2**20
        assert w < 256 and h < 256 and -128 <= x < 128 and -128 <= y < 128
        assert y >= -baseline and h + y <= lh - baseline, char
        end += (w*h + 1)//2
        assert end <= len(bitmap)
        if char != " ":
            assert w and h and any(bitmap[offset:end]), char
        else:
            assert not w and not h
    assert end == len(bitmap)
    # Representative four-digit RPM and ordinary decimal strings fit at full target.
    advance = {c: (g[1]+8)//16 for c, g in zip(chars, glyphs[1:])}
    assert sum(advance[c] for c in "8888") <= 366
    assert sum(advance[c] for c in "-88.888") <= 366
    assert len(bitmap) < 36000
    print(f"{px}px: {len(chars)} glyphs, {len(bitmap)} bytes of flash bitmap data; validated bounds/coverage.")

# Confirm RC4 max nominal readout fits vertically in each template (including
# separate-unit bars). Verify non-overlap of the requested text rectangles.
def bounds(var):
    m = re.search(rf"{re.escape(var)}\s*=\s*make_label\(s,\s*\"[^\"]*\",\s*(\d+),\s*(\d+),\s*(\d+),\s*(\d+),\s*(\d+),", ui)
    assert m, var
    return tuple(map(int, m.groups()))

def disjoint_vertical(a, b):
    assert a[1]+a[3] <= b[1], (a,b)

for role, var in [(28, "rpm_value"), (28, "boost_value"), (36, "single.value"), (28, "triple[0].value")]:
    x, y, w, h, base = bounds(var)
    assert base == role and h >= heights[sizes[role][-1]]
    assert x >= 0 and x+w <= 466 and y+h < 405
disjoint_vertical(bounds("rpm_value"), bounds("slot_units[0]"))
disjoint_vertical(bounds("slot_units[0]"), bounds("slot_titles[0]"))
disjoint_vertical(bounds("slot_titles[1]"), bounds("slot_units[1]"))
disjoint_vertical(bounds("slot_units[1]"), bounds("boost_value"))
assert bounds("boost_value")[1]+bounds("boost_value")[3] <= 364
disjoint_vertical(bounds("single.title"), bounds("single.value"))
disjoint_vertical(bounds("single.value"), bounds("single.unit"))
disjoint_vertical(bounds("triple[0].value"), bounds("triple[0].unit"))
disjoint_vertical(bounds("triple[0].unit"), bounds("triple[0].title"))
assert "x,278,152,56,28" in ui and "x+22,336,108,26,14" in ui
assert 278+56 <= 336
assert "separate?38:62" in ui and 38 >= heights[sizes[20][-1]]
assert "234,y+21,148,24,14" in ui and 24 >= heights[sizes[14][-1]]
assert "lv_obj_set_pos(bars[i], 78, y + 46)" in ui
assert -17+38 == 21 and 21+24 < 46 and 46+13 < 84-17
assert "if(level==PAGE_FONT_DEFAULT" not in ui, "Default must use raised scale on fixed pages too."
assert '"dash_fonts_large.c"' in (main / "CMakeLists.txt").read_text()
assert (root.parent / "index.html").read_text() == web
for role, targets in sizes.items():
    assert f"{role}:[{','.join(map(str,targets))}]" in web
assert "const raisedArcText=" in web and "raised?63:42" in web
print("RC4 enlarged text bounds, preserved row spacing, default fixed-page scale, and mirrored preview contract passed.")
