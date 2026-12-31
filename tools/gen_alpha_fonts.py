# -*- coding: utf-8 -*-
"""Generate anti-aliased Noto alpha font headers for PenOS panel:
cnfont.h (24x24 8-bit alpha), cjkfont.h (16x16 4-bit alpha),
latin16.h (10x16 4-bit alpha), digfont.h (80x100 4-bit alpha digits).
"""
import re, struct
import numpy as np
from PIL import Image, ImageDraw, ImageFont

ROOT = r"C:\Users\zhuzhu\Desktop\platform-tools"
SRC = ROOT + r"\penos-lite\src"
NOTO = r"C:\Windows\Fonts\NotoSansSC-VF.ttf"
gen = open(ROOT + r"\tools\gen-cnfont.py", encoding="utf-8").read()
CHARS = re.search(r'^CHARS\s*=\s*"([^"]*)"', gen, re.M).group(1)

def words_of(data):
    if len(data) % 4:
        data += b"\x00" * (4 - len(data) % 4)
    return [struct.unpack_from("<I", data, i)[0] for i in range(0, len(data), 4)]

def blit_alpha(font, ch, cw, chh, xy, weight, size):
    font.set_variation_by_axes([weight])
    im = Image.new("L", (cw, chh), 0)
    z = ImageDraw.Draw(im)
    z.text(xy, ch, font=font, fill=255, anchor="mm")
    return np.array(im, dtype=np.uint8)

def pack4(alpha):
    """alpha: HxW uint8 -> bytes, high nibble even x, low nibble odd x."""
    a = (alpha >> 4).astype(np.uint8)
    h, w = a.shape
    out = bytearray()
    for y in range(h):
        row = a[y]
        for x in range(0, w, 2):
            out.append((int(row[x]) << 4) | (int(row[x + 1]) if x + 1 < w else 0))
    return bytes(out)

# ---------- cnfont.h: 24x24 8-bit alpha ----------
font = ImageFont.truetype(NOTO, 22)
seen = set()
cns = []
for ch in CHARS:
    cp = ord(ch)
    if cp in seen:
        continue
    seen.add(cp)
    cns.append(cp)
cns.sort()
lines = ["#ifndef CNFONT_H", "#define CNFONT_H", "#include <stdint.h>",
         "#define CN_FONT_W 24", "#define CN_FONT_H 24",
         "typedef struct { uint32_t cp; uint32_t w[144]; } CnGlyph;",
         "static const CnGlyph CN_FONT[] = {"]
for cp in cns:
    a = blit_alpha(font, chr(cp), 24, 24, (12, 12), 700, 22)
    w = words_of(a.tobytes())
    lines.append("    {0x%04X, {%s}}," % (cp, ",".join("0x%08X" % v for v in w)))
lines.append("};")
lines.append("#define CN_FONT_COUNT %d" % len(cns))
lines.append("#endif")
open(SRC + r"\cnfont.h", "w", encoding="utf-8", newline="\n").write("\n".join(lines) + "\n")
print("cnfont", len(cns), flush=True)

# ---------- cjkfont.h: 16x16 4-bit alpha ----------
ranges = [(0x00B7, 0x00B7), (0x2000, 0x206F), (0x3000, 0x303F),
          (0x4E00, 0x9FFF), (0xFF00, 0xFFEF)]
cps = []
for lo, hi in ranges:
    cps.extend(range(lo, hi + 1))
cps = sorted(set(cps))
font = ImageFont.truetype(NOTO, 15)
lines = ["#ifndef CJKFONT_H", "#define CJKFONT_H", "#include <stdint.h>",
         "#define CJK_FONT_W 16", "#define CJK_FONT_H 16",
         "typedef struct { uint32_t cp; uint32_t w[32]; } CjkGlyph;",
         "static const CjkGlyph CJK_FONT[] = {"]
for cp in cps:
    a = blit_alpha(font, chr(cp), 16, 16, (8, 8), 500, 15)
    p = pack4(a)
    w = words_of(p)
    lines.append("    {0x%04X, {%s}}," % (cp, ",".join("0x%08X" % v for v in w)))
lines.append("};")
lines.append("#define CJK_FONT_COUNT %d" % len(cps))
lines.append("#endif")
open(SRC + r"\cjkfont.h", "w", encoding="utf-8", newline="\n").write("\n".join(lines) + "\n")
print("cjkfont", len(cps), flush=True)

# ---------- latin16.h: 10x16 4-bit alpha, cp 0x20..0x7E ----------
font = ImageFont.truetype(NOTO, 13)
lines = ["#ifndef LATIN16_H", "#define LATIN16_H", "#include <stdint.h>",
         "#define LATIN_FONT_W 10", "#define LATIN_FONT_H 16",
         "typedef struct { uint8_t cp; uint8_t pad[3]; uint32_t w[20]; } LatinGlyph;",
         "static const LatinGlyph LATIN_FONT[] = {"]
for cp in range(0x20, 0x7F):
    a = blit_alpha(font, chr(cp), 10, 16, (5, 8), 500, 13)
    if cp == 0x20:
        a = np.zeros((16, 10), dtype=np.uint8)
    p = pack4(a)
    w = words_of(p)
    lines.append("    {0x%02X, {0}, {%s}}," % (cp, ",".join("0x%08X" % v for v in w)))
lines.append("};")
lines.append("#define LATIN_FONT_COUNT 95")
lines.append("#endif")
open(SRC + r"\latin16.h", "w", encoding="utf-8", newline="\n").write("\n".join(lines) + "\n")
print("latin", flush=True)

# ---------- digfont.h: 80x100 4-bit alpha digits 0-9 ----------
size = 118
font = ImageFont.truetype(NOTO, size)
# check clipping
maxb = [0, 0, 0, 0]
for d in "0123456789":
    font.set_variation_by_axes([700])
    im = Image.new("L", (80, 100), 0)
    z = ImageDraw.Draw(im)
    z.text((40, 50), d, font=font, fill=255, anchor="mm")
    bb = im.getbbox()
    if bb:
        maxb[0] = min(maxb[0], bb[0]); maxb[1] = min(maxb[1], bb[1])
        maxb[2] = max(maxb[2], bb[2]); maxb[3] = max(maxb[3], bb[3])
print("digit bbox", maxb, flush=True)
lines = ["#ifndef DIGFONT_H", "#define DIGFONT_H", "#include <stdint.h>",
         "#define DIG_W 80", "#define DIG_H 100",
         "typedef struct { uint8_t ch; uint8_t pad[3]; uint32_t w[1000]; } DigGlyph;",
         "static const DigGlyph DIG_FONT[] = {"]
for d in "0123456789":
    a = blit_alpha(font, d, 80, 100, (40, 50), 700, size)
    p = pack4(a)
    w = words_of(p)
    lines.append("    {'%s', {0}, {%s}}," % (d, ",".join("0x%08X" % v for v in w)))
lines.append("};")
lines.append("#define DIG_FONT_COUNT 10")
lines.append("#endif")
open(SRC + r"\digfont.h", "w", encoding="utf-8", newline="\n").write("\n".join(lines) + "\n")
print("digfont", flush=True)
print("DONE", flush=True)
