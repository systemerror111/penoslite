# -*- coding: utf-8 -*-
"""Regenerate cnfont.h from HarmonyOS Sans SC Black with extra glyphs for papps."""
import re, struct
import numpy as np
from PIL import Image, ImageDraw, ImageFont

ROOT = r"C:\Users\zhuzhu\Desktop\platform-tools"
SRC = ROOT + r"\penos-lite\src"
FONT = r"C:\Users\zhuzhu\Documents\HarmonyOS_Sans_SC_Black.ttf"
gen = open(ROOT + r"\tools\gen-cnfont.py", encoding="utf-8").read()
CHARS = re.search(r'^CHARS\s*=\s*"([^"]*)"', gen, re.M).group(1)
EXTRA = "秒表开始暂停继续单圈重置上一圈当前圈个分倒计时分钟时间到完成单位换算长度重量温度厘米英寸千克磅摄氏度华氏度清空退格类别交换输入结果系统信息运行内存存储版本型号网络地址未连接小时天已用总计日历今天月年日一二三四五六星期低请充电圈作业帮典笔"

def words_of(data):
    if len(data) % 4:
        data += b"\x00" * (4 - len(data) % 4)
    return [struct.unpack_from("<I", data, i)[0] for i in range(0, len(data), 4)]

chars = CHARS + EXTRA
seen = set()
cps = []
for ch in chars:
    cp = ord(ch)
    if cp in seen:
        continue
    seen.add(cp)
    cps.append(cp)
cps.sort()
font = ImageFont.truetype(FONT, 22)
lines = ["#ifndef CNFONT_H", "#define CNFONT_H", "#include <stdint.h>",
         "#define CN_FONT_W 24", "#define CN_FONT_H 24",
         "typedef struct { uint32_t cp; uint32_t w[144]; } CnGlyph;",
         "static const CnGlyph CN_FONT[] = {"]
for cp in cps:
    im = Image.new("L", (24, 24), 0)
    ImageDraw.Draw(im).text((12, 12), chr(cp), font=font, fill=255, anchor="mm")
    a = np.array(im, dtype=np.uint8)
    lines.append("    {0x%04X, {%s}}," % (cp, ",".join("0x%08X" % v for v in words_of(a.tobytes()))))
lines += ["};", "#define CN_FONT_COUNT %d" % len(cps), "#endif"]
open(SRC + r"\cnfont.h", "w", encoding="utf-8", newline="\n").write("\n".join(lines) + "\n")
print("cnfont", len(cps))
