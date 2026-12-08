#!/usr/bin/env python3
"""
Python port of Adafruit-GFX's fontconvert, used to build the Latin-1 fonts in include/fonts/.

Generates a GFXfont header (as used by TFT_eSPI with LOAD_GFXFF) from a TrueType font. The
glyph data is produced the same way as fontconvert: 141 DPI, monochrome hinted rendering.

TFT_eSPI places free-font text by the largest ascent/descent of *any* glyph in the font, so
accented capitals like Ä/Ö/Ü would push all text down and break the row layout. With
--compact (the default), glyphs that exceed the ASCII ascent/descent are squeezed vertically
until they fit, the way LED station displays draw them.

Requires freetype-py:
    nix-shell -p 'python3.withPackages(p: [p.freetype-py])'   or   pip install freetype-py

Example:
    python3 tools/fontconvert.py FreeSansBold.ttf 24 --first 0x20 --last 0xFF \
        --name FreeSansBold24pt8b > include/fonts/FreeSansBold24pt8b.h
"""

import argparse
import re
import sys
import unicodedata

import freetype

DPI = 141  # Same as fontconvert, approximates a typical TFT


def render(face, codepoint, y_scale=1.0):
    """Render a glyph monochrome. Returns (rows, width, left, top, x_advance), rows are lists of 0/1."""
    if y_scale != 1.0:
        matrix = freetype.Matrix(0x10000, 0, 0, int(round(y_scale * 0x10000)))
        face.set_transform(matrix, freetype.Vector(0, 0))
    else:
        face.set_transform(freetype.Matrix(0x10000, 0, 0, 0x10000), freetype.Vector(0, 0))
    face.load_char(codepoint, freetype.FT_LOAD_TARGET_MONO)
    face.glyph.render(freetype.FT_RENDER_MODE_MONO)
    glyph = face.glyph
    bitmap = glyph.bitmap
    buf = bitmap.buffer
    rows = []
    for y in range(bitmap.rows):
        rows.append([(buf[y * bitmap.pitch + x // 8] >> (7 - (x & 7))) & 1 for x in range(bitmap.width)])
    if not any(any(row) for row in rows):
        # Blank glyphs (space): newer FreeType returns a 1x1 bitmap, fontconvert stored 0x0
        return [], 0, 0, 0, glyph.advance.x >> 6
    # x advance is taken from the untransformed glyph, so scaling never changes the spacing
    return rows, bitmap.width, glyph.bitmap_left, glyph.bitmap_top, glyph.advance.x >> 6


def squash(face, cp, max_ascent, max_descent):
    """Scale the whole glyph vertically until it fits the given ascent/descent."""
    scale = 1.0
    rows, width, left, top, _ = render(face, cp)
    while rows and (top > max_ascent or len(rows) - top > max_descent):
        ascent_scale = max_ascent / top if top > max_ascent else 1.0
        descent = len(rows) - top
        descent_scale = max_descent / descent if descent > max_descent else 1.0
        scale = min(scale - 0.005, scale * min(ascent_scale, descent_scale))
        rows, width, left, top, _ = render(face, cp, scale)
    return rows, width, left, top


def compact_accented(face, cp, rows, left, top, max_ascent, max_descent, size):
    """
    Fit an accented capital (e.g. Ä) into max_ascent: keep the accent as rendered, leave a small gap
    and squash only the base letter below it. Returns None if the glyph cannot be split that way.
    """
    decomposed = unicodedata.normalize("NFD", chr(cp))
    if len(decomposed) < 2 or face.get_char_index(ord(decomposed[0])) == 0:
        return None
    # The accent is everything above the first blank row
    blank = next((i for i, row in enumerate(rows) if not any(row)), None)
    if blank is None or len(rows) - top > max_descent:
        return None
    accent = rows[:blank]
    gap = max(1, round(size / 12))
    body_top_max = max_ascent - len(accent) - gap

    # Shrink the base letter until it fits below the accent
    base_cp = ord(decomposed[0])
    base_rows, _, base_left, base_top, _ = render(face, base_cp)
    scale = 1.0
    while base_top > body_top_max:
        scale = min(scale - 0.005, scale * body_top_max / base_top)
        if scale < 0.5:
            return None
        base_rows, _, base_left, base_top, _ = render(face, base_cp, scale)
    if len(base_rows) - base_top > max_descent:
        return None

    # Compose accent (placed at max_ascent) and base letter on a common canvas
    x_min = min(left, base_left)
    x_max = max(left + len(accent[0]), base_left + len(base_rows[0]))
    new_top = max_ascent
    bottom = min(base_top - len(base_rows), 0)
    canvas = [[0] * (x_max - x_min) for _ in range(new_top - bottom)]
    for y, row in enumerate(accent):
        for x, bit in enumerate(row):
            canvas[y][left - x_min + x] |= bit
    for y, row in enumerate(base_rows):
        for x, bit in enumerate(row):
            canvas[new_top - base_top + y][base_left - x_min + x] |= bit
    while canvas and not any(canvas[-1]):
        canvas.pop()
    return canvas, x_max - x_min, x_min, new_top


def parse_gfx_header(path):
    """Read bitmap bytes, glyph table, first codepoint and yAdvance from an existing GFXfont header."""
    text = re.sub(r"//.*", "", open(path).read())
    bitmap_src = re.search(r"Bitmaps\[\]\s*PROGMEM\s*=\s*\{(.*?)\}", text, re.S).group(1)
    bitmap = [int(b, 16) for b in re.findall(r"0x[0-9A-Fa-f]+", bitmap_src)]
    glyph_src = re.search(r"Glyphs\[\]\s*PROGMEM\s*=\s*\{(.*)\};", text, re.S).group(1)
    glyphs = [tuple(int(v) for v in g.split(",")) for g in re.findall(r"\{([^{}]*)\}", glyph_src)]
    font_src = re.search(r"GFXfont\s+\w+\s+PROGMEM\s*=\s*\{(.*?)\}", text, re.S).group(1)
    first, last, y_advance = (int(v, 0) for v in font_src.split(",")[2:5])
    assert len(glyphs) == last - first + 1, "glyph count does not match range"
    return bitmap, glyphs, first, y_advance


def main():
    parser = argparse.ArgumentParser(description=__doc__, formatter_class=argparse.RawDescriptionHelpFormatter)
    parser.add_argument("font", help="Path to the TrueType font")
    parser.add_argument("size", type=int, help="Font size in points")
    parser.add_argument("--first", type=lambda s: int(s, 0), default=0x20)
    parser.add_argument("--last", type=lambda s: int(s, 0), default=0x7E)
    parser.add_argument("--name", required=True, help="C identifier of the generated GFXfont")
    parser.add_argument("--base", help="Existing GFXfont header whose glyphs are reused verbatim for its range "
                                       "(keeps e.g. TFT_eSPI's ASCII glyphs pixel-identical)")
    parser.add_argument("--no-compact", dest="compact", action="store_false",
                        help="Keep glyphs that are taller than ASCII at their original height")
    args = parser.parse_args()

    face = freetype.Face(args.font)
    face.set_char_size(args.size << 6, 0, DPI, 0)

    base_bitmap, base_glyphs, base_first, base_y_advance = [], [], 0, None
    if args.base:
        base_bitmap, base_glyphs, base_first, base_y_advance = parse_gfx_header(args.base)

    def base_glyph(cp):
        idx = cp - base_first
        return base_glyphs[idx] if args.base and 0 <= idx < len(base_glyphs) else None

    # Vertical limits of the printable ASCII glyphs, the layout is designed around these
    max_ascent = 0
    max_descent = 0
    for cp in range(0x20, 0x7F):
        g = base_glyph(cp)
        if g:
            _, _, height, _, _, y_offset = g
            if height:
                max_ascent = max(max_ascent, -y_offset + 1)
                max_descent = max(max_descent, height + y_offset - 1)
            continue
        rows, _, _, top, _ = render(face, cp)
        if rows:
            max_ascent = max(max_ascent, top)
            max_descent = max(max_descent, len(rows) - top)

    bitmap = []
    glyphs = []
    bits = []

    for cp in range(args.first, args.last + 1):
        g = base_glyph(cp)
        if g:
            offset, width, height, advance, x_offset, y_offset = g
            size = (width * height + 7) // 8
            glyphs.append((len(bitmap), width, height, advance, x_offset, y_offset, cp))
            bitmap.extend(base_bitmap[offset:offset + size])
            continue
        if face.get_char_index(cp) == 0:
            # Not in the font (e.g. C1 control codes): empty glyph, nothing is drawn
            glyphs.append((len(bitmap), 0, 0, 0, 0, 1, cp))
            continue

        rows, width, left, top, advance = render(face, cp)
        if args.compact and rows and cp > 0x7E and (top > max_ascent or len(rows) - top > max_descent):
            compacted = compact_accented(face, cp, rows, left, top, max_ascent, max_descent, args.size)
            if compacted:
                rows, width, left, top = compacted
            else:
                rows, width, left, top = squash(face, cp, max_ascent, max_descent)

        for row in rows:
            bits.extend(row)
        # Pad the glyph to the next byte boundary
        while len(bits) % 8:
            bits.append(0)
        offset = len(bitmap)
        for i in range(0, len(bits), 8):
            byte = 0
            for b in bits[i:i + 8]:
                byte = (byte << 1) | b
            bitmap.append(byte)
        bits = []
        glyphs.append((offset, width, len(rows), advance, left, 1 - top, cp))

    y_advance = base_y_advance if base_y_advance is not None else face.size.height >> 6

    out = sys.stdout
    out.write(f"// Generated by tools/fontconvert.py from {args.font.split('/')[-1]} at {args.size}pt\n")
    if args.base:
        out.write(f"// Glyphs 0x{base_first:02X}-0x{base_first + len(base_glyphs) - 1:02X} copied from "
                  f"{args.base.split('/')[-1]}\n")
    out.write(f"// Range 0x{args.first:02X}-0x{args.last:02X}"
              f"{', accented glyphs compacted to ASCII line height' if args.compact else ''}\n")
    out.write("#pragma once\n\n")
    out.write(f"const uint8_t {args.name}Bitmaps[] PROGMEM = {{\n")
    for i in range(0, len(bitmap), 12):
        line = ", ".join(f"0x{b:02X}" for b in bitmap[i:i + 12])
        out.write(f"  {line}{',' if i + 12 < len(bitmap) else ' };'}\n")
    if not bitmap:
        out.write("  0x00 };\n")
    out.write(f"\nconst GFXglyph {args.name}Glyphs[] PROGMEM = {{\n")
    for i, (offset, w, h, adv, xo, yo, cp) in enumerate(glyphs):
        sep = "," if i + 1 < len(glyphs) else " };"
        label = chr(cp) if 0x20 < cp < 0x7F or cp > 0xA0 else ""
        label = label.replace("\\", "backslash")
        out.write(f"  {{ {offset:5d}, {w:3d}, {h:3d}, {adv:3d}, {xo:4d}, {yo:4d} }}{sep}   // 0x{cp:02X} {label}\n")
    out.write(f"\nconst GFXfont {args.name} PROGMEM = {{\n")
    out.write(f"  (uint8_t  *){args.name}Bitmaps,\n")
    out.write(f"  (GFXglyph *){args.name}Glyphs,\n")
    out.write(f"  0x{args.first:02X}, 0x{args.last:02X}, {y_advance} }};\n\n")
    out.write(f"// Approx. {len(bitmap) + len(glyphs) * 7 + 7} bytes\n")


if __name__ == "__main__":
    main()
