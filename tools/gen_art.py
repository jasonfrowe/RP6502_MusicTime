#!/usr/bin/env python3
"""Makes the fonts and the piano: images/*.bin and src/art.h. They are in Git, so this is only for changing them. Needs Pillow.

  tools/gen_art.py --ttf BarlowSemiCondensed-SemiBold.ttf --font-c rp6502/src/core/term/font.c

The title's letters are Barlow (https://github.com/jpt/barlow, SIL Open Font License), the small ones are the
Picocomputer's own (https://github.com/picocomputer/rp6502, BSD-3-Clause), with the icons below added."""

import argparse
import re
from pathlib import Path

from PIL import Image, ImageDraw, ImageFont

ROOT = Path(__file__).resolve().parent.parent
TITLE_H = 32  # Lines in a title glyph

# Glyphs of our own, from 0x80
ICONS = {
    "FOLDER": """
........
........
........
........
.###....
#####...
#######.
#######.
#######.
#######.
#######.
........
........
........
........
........""",
    "UP": """
........
........
........
...#....
..###...
.#####..
#######.
..###...
..###...
..###...
..###...
........
........
........
........
........""",
    "PLAY": """
........
........
........
.#......
.###....
.#####..
.#######
.#######
.#####..
.###....
.#......
........
........
........
........
........""",
    "PAUSE": """
........
........
........
.##..##.
.##..##.
.##..##.
.##..##.
.##..##.
.##..##.
.##..##.
.##..##.
........
........
........
........
........""",
    "STOP": """
........
........
........
........
.######.
.######.
.######.
.######.
.######.
.######.
........
........
........
........
........
........""",
    "ELLIPSIS": """
........
........
........
........
........
........
........
........
........
........
##.##.##
##.##.##
........
........
........
........""",
    "THUMB": "\n" + "\n".join(["..####.."] * 16),
    "TRACK": "\n" + "\n".join(["...##..."] * 16),
}


def ui_font(font_c):
    text = Path(font_c).read_text()

    def table(name):
        return [int(x, 16) for x in re.findall(r"0x[0-9a-fA-F]{2}\b", re.search(name + r"\[\] = \{(.*?)\};", text, re.S)[1])]
    low, high = table("FONT16_ASCII"), table("FONT16_CP437")
    assert len(low) == len(high) == 2048
    font = bytearray()
    for row in range(16):  # The fonts are row by row: each has all of the glyphs
        font += bytes(low[row * 128:row * 128 + 128] + high[row * 128:row * 128 + 128])
    names = {}

    def put(code, rows):
        for y, bits in enumerate(rows):
            font[y * 256 + code] = bits
    for n in range(9):  # A meter's cell, filled from the left
        put(0x80 + n, [0xFF00 >> n & 0xFF if 3 <= y < 13 else 0 for y in range(16)])
    names["METER"] = 0x80
    for i, (name, art) in enumerate(ICONS.items()):
        names[name] = 0x89 + i
        put(0x89 + i, [int(line.replace("#", "1").replace(".", "0"), 2) for line in art.split()])
    (ROOT / "images/ui_font.bin").write_bytes(font)
    return names


def title_font(ttf):
    font = ImageFont.truetype(ttf, 30)
    data, glyphs = bytearray(), []
    ascent = 26
    for code in range(32, 127):
        c = chr(code)
        left, _, right, _ = font.getbbox(c, anchor="ls")
        shift = max(0, -left)
        advance = round(font.getlength(c))
        width = max(right + shift, 1)
        img = Image.new("L", (width, TITLE_H))
        ImageDraw.Draw(img).text((shift, ascent), c, 255, font=font, anchor="ls")
        columns = (width + 3) // 4
        glyphs.append((len(data), columns, advance))
        for y in range(TITLE_H):
            for x in range(0, columns * 4, 4):
                byte = 0
                for i in range(4):  # Two bits a pixel, the first one highest
                    v = img.getpixel((x + i, y)) if x + i < width else 0
                    byte = byte << 2 | round(v / 85)
                data.append(byte)
    data += bytes(len(data) & 1)
    (ROOT / "images/title_font.bin").write_bytes(data)
    return len(data), glyphs


# The piano: 88 keys, a white one every 12 pixels from 8. Five lines, each shown many times over.
# A byte is a palette index: a key's own number, or one of these.
FELT, GAP, EDGE, FRONT, LIP = range(88, 93)
BLACK = {1, 3, 6, 8, 10}


def piano():
    lines = [[c] * 640 for c in (FELT, GAP, GAP, GAP, GAP)]
    spans, white = [], 0
    for key in range(88):
        if (key + 21) % 12 in BLACK:
            x = 8 + white * 12 - 4
            spans.append((x // 2, 4))
        else:
            x = 8 + white * 12
            for line, color in ((1, key), (2, key), (3, key), (4, LIP)):
                lines[line][x:x + 11] = [color] * 11
            spans.append((x // 2, 5))
            white += 1
    for key, (at, n) in enumerate(spans):
        if n == 4:
            lines[1][at * 2:at * 2 + 8] = [EDGE] + [key] * 6 + [EDGE]
            lines[2][at * 2:at * 2 + 8] = [EDGE] + [FRONT] * 6 + [EDGE]
    assert white == 52
    (ROOT / "images/piano.bin").write_bytes(bytes(b for line in lines for b in line))
    return spans


def main():
    args = argparse.ArgumentParser(description=__doc__, formatter_class=argparse.RawDescriptionHelpFormatter)
    args.add_argument("--ttf", required=True)
    args.add_argument("--font-c", required=True)
    args = args.parse_args()
    names = ui_font(args.font_c)
    size, glyphs = title_font(args.ttf)
    spans = piano()

    def rows(values, n=12):
        values = [str(v) for v in values]
        return "".join("    " + ", ".join(values[i:i + n]) + ",\n" for i in range(0, len(values), n))
    out = "// Made by tools/gen_art.py\n#ifndef ART_H\n#define ART_H\n\n#include <stdint.h>\n\n"
    for name, code in names.items():
        out += f"#define GLYPH_{name} 0x{code:02X}\n"
    out += f"\n#define TITLE_FONT_SIZE {size}u\n#define TITLE_FONT_LINES {TITLE_H}\n\n"
    for name, value in zip(("FELT", "GAP", "EDGE", "FRONT", "LIP"), range(FELT, LIP + 1)):
        out += f"#define PIANO_{name} {value}\n"
    out += "\n#ifdef ART_TABLES\n// Characters 32 to 126: where the glyph is, its bytes a line, and the pixels to the next letter\n"
    out += "static const uint16_t title_at[95] = {\n" + rows(g[0] for g in glyphs) + "};\n"
    out += "static const uint8_t title_columns[95] = {\n" + rows(g[1] for g in glyphs) + "};\n"
    out += "static const uint8_t title_advance[95] = {\n" + rows(g[2] for g in glyphs) + "};\n"
    out += "// Where each key's lane is in a line of the roll, in bytes; and which keys are white\n"
    out += "static const uint16_t key_at[88] = {\n" + rows(s[0] for s in spans) + "};\n"
    out += "static const uint8_t key_white[88] = {\n" + rows((int(s[1] == 5) for s in spans), 24) + "};\n"
    out += "#endif\n\n#endif\n"
    (ROOT / "src/art.h").write_text(out)
    print(size, "bytes of title font")


main()
