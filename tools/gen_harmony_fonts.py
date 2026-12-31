# -*- coding: utf-8 -*-
"""Regenerate all alpha font headers from HarmonyOS_Sans_SC_Black.ttf:
cnfont.h (24x24 8-bit), cjkfont.h (16x16 4-bit), latin16.h (10x16 4-bit),
digfont.h (80x100 4-bit digits), bigfont.h (52x56 4-bit ASCII for fb_text).
"""
import re, struct
import numpy as np
from PIL import Image, ImageDraw, ImageFont

ROOT = r"C:\Users\zhuzhu\Desktop\platform-tools"
SRC = ROOT + r"\penos-lite\src"
FONT = r"C:\Users\zhuzhu\Documents\HarmonyOS_Sans_SC_Black.ttf"
gen = open(ROOT + r"\tools\gen-cnfont.py", encoding="utf-8").read()
CHARS = re.search(r'^CHARS\s*=\s*"([^"]*)"', gen, re.M).group(1)

def words_of(data):
    if len(data) % 4:
        data += b"\x00" * (4 - len(data) % 4)
    return [struct.unpack_from("<I", data, i)[0] for i in range(0, len(data), 4)]

def blit(font, ch, cw, chh, xy):
    im = Image.new("L", (cw, chh), 0)
    ImageDraw.Draw(im).text(xy, ch, font=font, fill=255, anchor="mm")
    return np.array(im, dtype=np.uint8)

def pack4(alpha):
    a = (alpha >> 4).astype(np.uint8)
    h, w = a.shape
    out = bytearray()
    for y in range(h):
        row = a[y]
        for x in range(0, w, 2):
            out.append((int(row[x]) << 4) | (int(row[x + 1]) if x + 1 < w else 0))
    return bytes(out)

# ---- cnfont.h ----
f = ImageFont.truetype(FONT, 22)
seen = set(); cns = []
for ch in CHARS:
    cp = ord(ch)
    if cp in seen: continue
    seen.add(cp); cns.append(cp)
cns.sort()
lines = ["#ifndef CNFONT_H", "#define CNFONT_H", "#include <stdint.h>",
         "#define CN_FONT_W 24", "#define CN_FONT_H 24",
         "typedef struct { uint32_t cp; uint32_t w[144]; } CnGlyph;",
         "static const CnGlyph CN_FONT[] = {"]
for cp in cns:
    a = blit(f, chr(cp), 24, 24, (12, 12))
    lines.append("    {0x%04X, {%s}}," % (cp, ",".join("0x%08X" % v for v in words_of(a.tobytes()))))
lines += ["};", "#define CN_FONT_COUNT %d" % len(cns), "#endif"]
open(SRC + r"\cnfont.h", "w", encoding="utf-8", newline="\n").write("\n".join(lines) + "\n")
print("cnfont", len(cns), flush=True)

# ---- cjkfont.h ----
ranges = [(0x00B7, 0x00B7), (0x2000, 0x206F), (0x3000, 0x303F), (0x4E00, 0x9FFF), (0xFF00, 0xFFEF)]
cps = []
for lo, hi in ranges: cps.extend(range(lo, hi + 1))
cps = sorted(set(cps))
f = ImageFont.truetype(FONT, 15)
lines = ["#ifndef CJKFONT_H", "#define CJKFONT_H", "#include <stdint.h>",
         "#define CJK_FONT_W 16", "#define CJK_FONT_H 16",
         "typedef struct { uint32_t cp; uint32_t w[32]; } CjkGlyph;",
         "static const CjkGlyph CJK_FONT[] = {"]
for cp in cps:
    a = blit(f, chr(cp), 16, 16, (8, 8))
    lines.append("    {0x%04X, {%s}}," % (cp, ",".join("0x%08X" % v for v in words_of(pack4(a)))))
lines += ["};", "#define CJK_FONT_COUNT %d" % len(cps), "#endif"]
open(SRC + r"\cjkfont.h", "w", encoding="utf-8", newline="\n").write("\n".join(lines) + "\n")
print("cjkfont", len(cps), flush=True)

# ---- latin16.h (10x16, 0x20..0x7E) ----
f = ImageFont.truetype(FONT, 13)
lines = ["#ifndef LATIN16_H", "#define LATIN16_H", "#include <stdint.h>",
         "#define LATIN_FONT_W 10", "#define LATIN_FONT_H 16",
         "typedef struct { uint8_t cp; uint8_t pad[3]; uint32_t w[20]; } LatinGlyph;",
         "static const LatinGlyph LATIN_FONT[] = {"]
for cp in range(0x20, 0x7F):
    a = np.zeros((16, 10), dtype=np.uint8) if cp == 0x20 else blit(f, chr(cp), 10, 16, (5, 8))
    lines.append("    {0x%02X, {0}, {%s}}," % (cp, ",".join("0x%08X" % v for v in words_of(pack4(a)))))
lines += ["};", "#define LATIN_FONT_COUNT 95", "#endif"]
open(SRC + r"\latin16.h", "w", encoding="utf-8", newline="\n").write("\n".join(lines) + "\n")
print("latin", flush=True)

# ---- digfont.h (80x100 4-bit digits), auto-fit size ----
size = 104
while size > 40:
    f = ImageFont.truetype(FONT, size)
    ok = True
    for d in "0123456789":
        a = blit(f, d, 80, 100, (40, 50))
        ys, xs = np.where(a > 0)
        if len(xs) == 0: continue
        if xs.min() < 1 or xs.max() > 78 or ys.min() < 1 or ys.max() > 98:
            ok = False; break
    if ok: break
    size -= 2
print("digit size", size, flush=True)
f = ImageFont.truetype(FONT, size)
lines = ["#ifndef DIGFONT_H", "#define DIGFONT_H", "#include <stdint.h>",
         "#define DIG_W 80", "#define DIG_H 100",
         "typedef struct { uint8_t ch; uint8_t pad[3]; uint32_t w[1000]; } DigGlyph;",
         "static const DigGlyph DIG_FONT[] = {"]
for d in "0123456789":
    a = blit(f, d, 80, 100, (40, 50))
    lines.append("    {'%s', {0}, {%s}}," % (d, ",".join("0x%08X" % v for v in words_of(pack4(a)))))
lines += ["};", "#define DIG_FONT_COUNT 10", "#endif"]
open(SRC + r"\digfont.h", "w", encoding="utf-8", newline="\n").write("\n".join(lines) + "\n")
print("digfont", flush=True)

# ---- bigfont.h (52x56 4-bit ASCII for fb_text, cp 0x20..0x7E) ----
BW, BH = 52, 56
size = 60
while size > 28:
    f = ImageFont.truetype(FONT, size)
    ok = True
    for cp in range(0x21, 0x7F):
        a = blit(f, chr(cp), BW, BH, (BW // 2, BH // 2))
        ys, xs = np.where(a > 0)
        if len(xs) == 0: continue
        if xs.min() < 1 or xs.max() > BW - 2 or ys.min() < 1 or ys.max() > BH - 2:
            ok = False; break
    if ok: break
    size -= 2
print("bigfont size", size, flush=True)
f = ImageFont.truetype(FONT, size)
words = (BW * BH) // 2 // 4
lines = ["#ifndef BIGFONT_H", "#define BIGFONT_H", "#include <stdint.h>",
         "#define BIG_W 52", "#define BIG_H 56",
         "typedef struct { uint8_t cp; uint8_t pad[3]; uint32_t w[%d]; } BigGlyph;" % words,
         "static const BigGlyph BIG_FONT[] = {"]
for cp in range(0x20, 0x7F):
    a = np.zeros((BH, BW), dtype=np.uint8) if cp == 0x20 else blit(f, chr(cp), BW, BH, (BW // 2, BH // 2))
    lines.append("    {0x%02X, {0}, {%s}}," % (cp, ",".join("0x%08X" % v for v in words_of(pack4(a)))))
lines += ["};", "#define BIG_FONT_COUNT 95", "#endif"]
open(SRC + r"\bigfont.h", "w", encoding="utf-8", newline="\n").write("\n".join(lines) + "\n")
print("bigfont done", flush=True)
