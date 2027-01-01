# Large Montserrat readout fonts
The 56 px and 64 px fonts are generated offline from the **same Montserrat Medium source** used by LVGL v9.6.1's built-in fonts. See the accompanying SIL Open Font License.

- Upstream input: [Montserrat-Medium.ttf](https://github.com/lvgl/lvgl/blob/v9.6.1/scripts/generators/built_in_font/Montserrat-Medium.ttf) (Git blob `6e079f6984098cc53f68a24390936a73a6dcd944`).
- Regenerate using Python with Pillow: `python firmware/tools/fonts/generate_large_fonts.py /path/to/Montserrat-Medium.ttf`.
- The committed `firmware/main/dash_fonts_large.c` contains just the digits, punctuation and current unit characters needed by numeric readouts (not the full alphabet); smaller standard LVGL fonts are used for all titles and controls. Uncompressed, packed 4bpp const data in flash; no runtime rasterizer or dynamically allocated font object. The generator validates the source Git blob and discovers the units from the channel table. Update generated fonts when new units add characters.
- The ordinary ESP-IDF build compiles the committed C data, with no download, generator or Pillow dependency. Font resources still use LVGL's normal glyph draw buffers; hardware memory/refresh checks remain required.
