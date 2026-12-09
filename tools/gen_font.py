#!/usr/bin/env python3
"""Generator czcionek LVGL 8 (format lv_font_fmt_txt, 4 bpp, bez kompresji) z polskimi znakami.

Zamiennik lv_font_conv dzialajacy lokalnie (Pillow + FreeType), bez pobierania niczego z sieci.
Tekst: Montserrat-Medium.ttf, symbole LV_SYMBOL_*: FontAwesome5 - oba pliki z lib/lvgl/scripts/built_in_font.

Uzycie (z katalogu projektu):
    python3 tools/gen_font.py 14 src/fonts/font_pl_14.c
    python3 tools/gen_font.py 16 src/fonts/font_pl_16.c
"""
import os
import sys
from PIL import ImageFont

HERE = os.path.dirname(os.path.abspath(__file__))
FONT_DIR = os.path.join(HERE, "..", "lib", "lvgl", "scripts", "built_in_font")
TEXT_FONT = os.path.join(FONT_DIR, "Montserrat-Medium.ttf")
SYM_FONT = os.path.join(FONT_DIR, "FontAwesome5-Solid+Brands+Regular.woff")

# ASCII, Latin-1 + Latin Extended-A (wszystkie polskie litery i wiekszosc europejskich),
# cyrylica, typografia (myslniki, cudzyslowy, wielokropek), euro
TEXT_RANGES = [(0x20, 0x7F), (0xA0, 0x17F), (0x400, 0x45F), (0x2010, 0x2027), (0x20AC, 0x20AC)]

# te same symbole co we wbudowanych czcionkach LVGL (LV_SYMBOL_*)
SYMBOLS = [61441, 61448, 61451, 61452, 61453, 61457, 61459, 61461, 61465, 61468, 61473, 61478, 61479, 61480,
           61502, 61507, 61512, 61515, 61516, 61517, 61521, 61522, 61523, 61524, 61543, 61544, 61550, 61552,
           61553, 61556, 61559, 61560, 61561, 61563, 61587, 61589, 61636, 61637, 61639, 61641, 61664, 61671,
           61674, 61683, 61724, 61732, 61787, 61931, 62016, 62017, 62018, 62019, 62020, 62087, 62099, 62212,
           62189, 62810, 63426, 63650]


def render(font, cp, notdef):
    """Zwraca (bitmapa 4bpp jako lista wartosci 0..15, w, h, ofs_x, ofs_y, adv_w) albo None gdy brak glifu."""
    ch = chr(cp)
    ascent, _ = font.getmetrics()
    im, (ox, oy) = font.getmask2(ch, mode="L")
    w, h = im.size
    data = bytes(im)
    if notdef is not None and w > 0 and (w, h, data) == notdef:
        return None
    adv = font.getlength(ch)
    px = [(v * 15 + 127) // 255 for v in data]
    # przytnij puste wiersze/kolumny (FreeType czasem dodaje margines)
    if w and h:
        rows = [px[y * w:(y + 1) * w] for y in range(h)]
        top = next((y for y in range(h) if any(rows[y])), None)
        if top is None:
            w = h = 0
            px = []
        else:
            bottom = max(y for y in range(h) if any(rows[y]))
            left = min(x for x in range(w) if any(rows[y][x] for y in range(h)))
            right = max(x for x in range(w) if any(rows[y][x] for y in range(h)))
            px = [rows[y][x] for y in range(top, bottom + 1) for x in range(left, right + 1)]
            ox += left
            oy += top
            w, h = right - left + 1, bottom - top + 1
    ofs_y = ascent - oy - h
    return px, w, h, ox, ofs_y, int(round(adv * 16))


def notdef_of(font):
    im, _ = font.getmask2(chr(0x10FFFD), mode="L")
    return (im.size[0], im.size[1], bytes(im))


def main():
    size = int(sys.argv[1])
    out = sys.argv[2]
    name = os.path.splitext(os.path.basename(out))[0]

    text = ImageFont.truetype(TEXT_FONT, size)
    sym = ImageFont.truetype(SYM_FONT, size)
    nd_text = notdef_of(text)
    nd_sym = notdef_of(sym)

    glyphs = []   # (cp, px, w, h, ofs_x, ofs_y, adv_w)
    for a, b in TEXT_RANGES:
        for cp in range(a, b + 1):
            g = render(text, cp, nd_text)
            if g:
                glyphs.append((cp,) + g)
    for cp in sorted(set(SYMBOLS)):
        g = render(sym, cp, nd_sym)
        if g:
            glyphs.append((cp,) + g)
    glyphs.sort(key=lambda g: g[0])

    bitmap = []
    dscs = []
    for cp, px, w, h, ox, oy, adv in glyphs:
        idx = len(bitmap)
        # 4 bpp, piksele upakowane ciagle (starsza polowka bajtu pierwsza), glif od pelnego bajtu
        for i in range(0, len(px), 2):
            hi = px[i]
            lo = px[i + 1] if i + 1 < len(px) else 0
            bitmap.append((hi << 4) | lo)
        dscs.append((idx, adv, w, h, ox, oy, cp))

    # wysokosc linii liczona z liter polskich i liter z ogonkami w dol; rzadkie znaki (np. Å) i ikony moga lekko wystawac
    ref = set(ord(c) for c in "ĄĆĘŁŃÓŚŹŻąćęłńóśźżgjpqy|()")
    latin = [d for d in dscs if d[3] and d[6] in ref]
    top = max((oy + h) for _, _, w, h, ox, oy, _ in latin)
    bottom = min(oy for _, _, w, h, ox, oy, _ in latin)
    line_height = top - bottom
    base_line = -bottom

    first = glyphs[0][0]
    offsets = [g[0] - first for g in glyphs]
    assert offsets[-1] < 65536

    L = []
    L.append("/* Wygenerowane przez tools/gen_font.py - nie edytowac recznie.")
    L.append(f" * Rozmiar {size} px, 4 bpp, {len(glyphs)} znakow: ASCII, Latin-1, Latin Extended-A (PL), cyrylica, symbole LVGL. */")
    L.append('#include "lvgl.h"\n')
    L.append("static LV_ATTRIBUTE_LARGE_CONST const uint8_t glyph_bitmap[] = {")
    for i in range(0, len(bitmap), 24):
        L.append("    " + ", ".join(f"0x{v:02x}" for v in bitmap[i:i + 24]) + ",")
    L.append("};\n")
    L.append("static const lv_font_fmt_txt_glyph_dsc_t glyph_dsc[] = {")
    L.append("    {.bitmap_index = 0, .adv_w = 0, .box_w = 0, .box_h = 0, .ofs_x = 0, .ofs_y = 0} /* id = 0 zarezerwowane */,")
    for idx, adv, w, h, ox, oy, cp in dscs:
        L.append(f"    {{.bitmap_index = {idx}, .adv_w = {adv}, .box_w = {w}, .box_h = {h}, .ofs_x = {ox}, .ofs_y = {oy}}}, /* U+{cp:04X} */")
    L.append("};\n")
    L.append("static const uint16_t unicode_list_0[] = {")
    for i in range(0, len(offsets), 12):
        L.append("    " + ", ".join(f"0x{v:x}" for v in offsets[i:i + 12]) + ",")
    L.append("};\n")
    L.append("static const lv_font_fmt_txt_cmap_t cmaps[] = {")
    L.append(f"    {{.range_start = {first}, .range_length = {offsets[-1] + 1}, .glyph_id_start = 1,")
    L.append(f"     .unicode_list = unicode_list_0, .glyph_id_ofs_list = NULL, .list_length = {len(offsets)}, .type = LV_FONT_FMT_TXT_CMAP_SPARSE_TINY}}")
    L.append("};\n")
    L.append("#if LVGL_VERSION_MAJOR == 8")
    L.append("static lv_font_fmt_txt_glyph_cache_t cache;")
    L.append("#endif\n")
    L.append("static const lv_font_fmt_txt_dsc_t font_dsc = {")
    L.append("    .glyph_bitmap = glyph_bitmap,")
    L.append("    .glyph_dsc = glyph_dsc,")
    L.append("    .cmaps = cmaps,")
    L.append("    .kern_dsc = NULL,")
    L.append("    .kern_scale = 0,")
    L.append("    .cmap_num = 1,")
    L.append("    .bpp = 4,")
    L.append("    .kern_classes = 0,")
    L.append("    .bitmap_format = 0,")
    L.append("#if LVGL_VERSION_MAJOR == 8")
    L.append("    .cache = &cache")
    L.append("#endif")
    L.append("};\n")
    L.append(f"const lv_font_t {name} = {{")
    L.append("    .get_glyph_dsc = lv_font_get_glyph_dsc_fmt_txt,")
    L.append("    .get_glyph_bitmap = lv_font_get_bitmap_fmt_txt,")
    L.append(f"    .line_height = {line_height},")
    L.append(f"    .base_line = {base_line},")
    L.append("    .subpx = LV_FONT_SUBPX_NONE,")
    L.append("    .underline_position = -1,")
    L.append("    .underline_thickness = 1,")
    L.append("    .dsc = &font_dsc,")
    L.append("    .fallback = NULL,")
    L.append("    .user_data = NULL,")
    L.append("};")
    with open(out, "w") as f:
        f.write("\n".join(L) + "\n")
    print(f"{out}: {len(glyphs)} znakow, line_height {line_height}, base_line {base_line}, bitmapa {len(bitmap)} B")


if __name__ == "__main__":
    main()
