# tools

面板/字库/OCL 渲染引擎的构建脚本与源码（不包含第三方源码和 Zig 工具链）。

## 目录

- `oclrender/oclrender.cpp`、`oclrender/qjs_ver.h`：OCL HTML/CSS/JS 渲染器源码（QuickJS + LiteHTML + gumbo，
  输出 560×170 RGB565）
- `build_oclrender.ps1`：用 Zig 将 `oclrender` 交叉编译为静态 `arm-linux-musleabi` 可执行文件（strip 后约 4.8MB）
- `gen_harmony_fonts.py`：从 `HarmonyOS_Sans_SC_Black.ttf` 生成 `cnfont.h`（24px 8-bit alpha）、
  `cjkfont.h`（16px 4-bit alpha，U+00B7、U+2000-206F、U+3000-303F、U+4E00-9FFF、U+FF00-FFEF）、
  `latin16.h`、`digfont.h`
- `gen_bigfont.py`：生成 `fb_text` 使用的 64×56 ASCII 抗锯齿字库 `bigfont.h`（原 5×7 点阵的替代）
- `gen_alpha_fonts.py`：Noto 版本的旧生成脚本（历史参考）

## 构建 oclrender 的第三方依赖

构建前把源码放到 `tools/src/`（这些目录已在 `.gitignore` 中忽略）：

| 目录 | 项目 | 来源 |
| --- | --- | --- |
| `tools/src/quickjs-2024-01-13/` | QuickJS | https://bellard.org/quickjs/quickjs-2024-01-13.tar.xz |
| `tools/src/litehtml-0.5/` | LiteHTML 0.5（`src/gumbo` 已自带 gumbo-parser） | https://github.com/litehtml/litehtml/tree/v0.5 |
| `tools/src/oclrender/` | 本仓库源码（`oclrender.cpp`、`qjs_ver.h`） | 仓库内 |

构建时还需要在 `tools/zig/zzig-x86_64-windows-0.17.1/zig.exe` 放置 Zig 0.17.1（或用同名路径）。

```powershell
powershell -NoProfile -ExecutionPolicy Bypass -File .\tools\build_oclrender.ps1
# 输出: penos-lite/build/oclrender
```

## 重新生成字库

```powershell
python tools\gen_harmony_fonts.py   # 需要 C:\Users\zhuzhu\Documents\HarmonyOS_Sans_SC_Black.ttf（可改脚本中的 FONT 路径）
python tools\gen_bigfont.py
# 之后运行 penos-lite/scripts/build.ps1 重新编译面板
```
