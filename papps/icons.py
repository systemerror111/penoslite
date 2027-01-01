# -*- coding: utf-8 -*-
"""Generate 96x96 RGB565 icon.rgb for papps."""
import sys, struct
from PIL import Image, ImageDraw

def icon_for(kind):
    im = Image.new("RGB", (96, 96), (0xE8, 0xDE, 0xF8))
    d = ImageDraw.Draw(im)
    if kind == "stopwatch":
        d.rounded_rectangle((0, 0, 95, 95), radius=24, fill=(0x67, 0x50, 0xA4))
        d.ellipse((20, 26, 76, 82), outline=(255, 255, 255), width=6)
        d.rectangle((42, 12, 54, 28), fill=(255, 255, 255))
        d.rectangle((18, 20, 34, 30), fill=(255, 255, 255))
        d.line((48, 54, 48, 34), fill=(255, 255, 255), width=5)
        d.line((48, 54, 64, 62), fill=(0xE8, 0xDE, 0xF8), width=5)
        d.ellipse((43, 49, 53, 59), fill=(255, 255, 255))
    elif kind == "timer":
        d.rounded_rectangle((0, 0, 95, 95), radius=24, fill=(0x00, 0x6D, 0x77))
        d.polygon([(24, 22), (72, 22), (48, 50)], fill=(255, 255, 255))
        d.polygon([(24, 78), (72, 78), (48, 50)], fill=(0xE8, 0xDE, 0xF8))
        d.rectangle((24, 14, 72, 22), fill=(255, 255, 255))
        d.rectangle((24, 78, 72, 86), fill=(255, 255, 255))
        d.rectangle((42, 6, 54, 16), fill=(255, 255, 255))
    elif kind == "unitconvert":
        d.rounded_rectangle((0, 0, 95, 95), radius=24, fill=(0x2E, 0x6F, 0xD9))
        d.polygon([(16, 34), (52, 34), (52, 22), (74, 40), (52, 58), (52, 46), (16, 46)], fill=(255, 255, 255))
        d.polygon([(80, 62), (44, 62), (44, 50), (22, 68), (44, 86), (44, 74), (80, 74)], fill=(0xE8, 0xDE, 0xF8))
    elif kind == "sysinfo":
        d.rounded_rectangle((0, 0, 95, 95), radius=24, fill=(0x14, 0x6C, 0x2E))
        d.ellipse((36, 14, 60, 38), outline=(255, 255, 255), width=6)
        d.rectangle((43, 30, 53, 60), fill=(255, 255, 255))
        d.ellipse((40, 66, 56, 82), fill=(255, 255, 255))
        d.rectangle((16, 20, 26, 76), fill=(0xE8, 0xDE, 0xF8))
        d.rectangle((70, 30, 80, 76), fill=(0xE8, 0xDE, 0xF8))
    elif kind == "worldclock":
        d.rounded_rectangle((0, 0, 95, 95), radius=24, fill=(0x00, 0x5C, 0x8C))
        d.ellipse((16, 16, 80, 80), outline=(255, 255, 255), width=6)
        d.line((48, 48, 48, 28), fill=(255, 255, 255), width=5)
        d.line((48, 48, 64, 58), fill=(255, 255, 255), width=5)
        d.line((48, 48, 32, 58), fill=(0xE8, 0xDE, 0xF8), width=4)
    elif kind == "metronome":
        d.rounded_rectangle((0, 0, 95, 95), radius=24, fill=(0x79, 0x2E, 0x8A))
        d.polygon([(30, 22), (66, 22), (78, 80), (18, 80)], fill=(255, 255, 255))
        d.line((48, 68, 68, 30), fill=(0x79, 0x2E, 0x8A), width=5)
        d.ellipse((60, 24, 72, 36), fill=(0x79, 0x2E, 0x8A))
        d.ellipse((36, 50, 60, 74), fill=(0xE8, 0xDE, 0xF8))
    elif kind == "habits":
        d.rounded_rectangle((0, 0, 95, 95), radius=24, fill=(0x14, 0x6C, 0x2E))
        for i in range(3):
            y = 22 + i * 20
            d.rounded_rectangle((18, y, 78, y + 12), radius=6, fill=(255, 255, 255))
            if i < 2:
                d.rectangle((26, y + 4, 38, y + 8), fill=(0x14, 0x6C, 0x2E))
        d.ellipse((62, 62, 80, 80), fill=(0xE8, 0xDE, 0xF8))
    elif kind == "baseconv":
        d.rounded_rectangle((0, 0, 95, 95), radius=24, fill=(0x4A, 0x44, 0x55))
        d.rectangle((18, 20, 78, 34), fill=(255, 255, 255))
        d.rectangle((18, 40, 78, 52), fill=(0xE8, 0xDE, 0xF8))
        d.rectangle((18, 58, 78, 70), fill=(0xB0, 0xA8, 0xC0))
        d.rectangle((30, 40, 38, 52), fill=(0x4A, 0x44, 0x55))
        d.rectangle((52, 40, 60, 52), fill=(0x4A, 0x44, 0x55))
        d.rectangle((24, 58, 32, 70), fill=(0x4A, 0x44, 0x55))
        d.rectangle((42, 58, 50, 70), fill=(0x4A, 0x44, 0x55))
        d.rectangle((60, 58, 68, 70), fill=(0x4A, 0x44, 0x55))
    elif kind == "sketch":
        d.rounded_rectangle((0, 0, 95, 95), radius=24, fill=(0xE8, 0xDE, 0xF8))
        d.polygon([(20, 70), (28, 48), (62, 18), (76, 32), (50, 66)], fill=(0x67, 0x50, 0xA4))
        d.polygon([(20, 70), (28, 48), (36, 60)], fill=(0xB3, 0x26, 0x1E))
        d.line((28, 48, 62, 18), fill=(255, 255, 255), width=4)
    else:  # calendar
        d.rounded_rectangle((0, 0, 95, 95), radius=24, fill=(0xB3, 0x26, 0x1E))
        d.rounded_rectangle((16, 22, 80, 82), radius=10, fill=(255, 255, 255))
        d.rectangle((16, 22, 80, 38), fill=(0xE8, 0xDE, 0xF8))
        d.rectangle((30, 14, 38, 30), fill=(255, 255, 255))
        d.rectangle((58, 14, 66, 30), fill=(255, 255, 255))
        for r in range(2):
            for c in range(4):
                x = 26 + c * 14
                y = 46 + r * 14
                d.rectangle((x, y, x + 8, y + 8), fill=(0x67, 0x50, 0xA4))
    return im

def rgb565_bytes(im):
    px = im.load()
    out = bytearray()
    for y in range(96):
        for x in range(96):
            r, g, b = px[x, y]
            v = ((r & 0xF8) << 8) | ((g & 0xFC) << 3) | (b >> 3)
            out += struct.pack("<H", v)
    return bytes(out)

if __name__ == "__main__":
    kind, out = sys.argv[1], sys.argv[2]
    open(out, "wb").write(rgb565_bytes(icon_for(kind)))
    print("icon", kind, out)
