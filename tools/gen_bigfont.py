# -*- coding: utf-8 -*-
import struct
import numpy as np
from PIL import Image, ImageDraw, ImageFont

SRC = r"C:\Users\zhuzhu\Desktop\platform-tools\penos-lite\src"
FONT = r"C:\Users\zhuzhu\Documents\HarmonyOS_Sans_SC_Black.ttf"
BW, BH = 64, 56

def words_of(data):
    if len(data) % 4:
        data += b"\x00" * (4 - len(data) % 4)
    return [struct.unpack_from("<I", data, i)[0] for i in range(0, len(data), 4)]

def blit(font, ch):
    im = Image.new("L", (BW, BH), 0)
    ImageDraw.Draw(im).text((BW // 2, BH // 2), ch, font=font, fill=255, anchor="mm")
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

size = 80
while size > 28:
    f = ImageFont.truetype(FONT, size)
    ok = True
    for cp in range(0x21, 0x7F):
        if 0x61 <= cp <= 0x7A:
            continue  # fb_text uppercases everything; lowercase glyphs unused
        a = blit(f, chr(cp))
        ys, xs = np.where(a > 0)
        if len(xs) == 0:
            continue
        if xs.min() < 1 or xs.max() > BW - 2 or ys.min() < 1 or ys.max() > BH - 2:
            ok = False
            break
    if ok:
        break
    size -= 2
print("bigfont size", size)
f = ImageFont.truetype(FONT, size)
words = (BW * BH) // 2 // 4
lines = ["#ifndef BIGFONT_H", "#define BIGFONT_H", "#include <stdint.h>",
         "#define BIG_W %d" % BW, "#define BIG_H %d" % BH,
         "typedef struct { uint8_t cp; uint8_t pad[3]; uint32_t w[%d]; } BigGlyph;" % words,
         "static const BigGlyph BIG_FONT[] = {"]
for cp in range(0x20, 0x7F):
    a = np.zeros((BH, BW), dtype=np.uint8) if cp == 0x20 else blit(f, chr(cp))
    lines.append("    {0x%02X, {0}, {%s}}," % (cp, ",".join("0x%08X" % v for v in words_of(pack4(a)))))
lines += ["};", "#define BIG_FONT_COUNT 95", "#endif"]
open(SRC + r"\bigfont.h", "w", encoding="utf-8", newline="\n").write("\n".join(lines) + "\n")
print("bigfont done")
