# 作业帮词典笔D2 · PenOS Lite

适用于 **作业帮词典笔 D2**（LomboTech N7，Linux 4.19，armv7l，glibc 2.25 armhf，560×170 屏幕）的
轻量第三方桌面/应用面板。不刷 bootloader、不动系统分区，只写 `/data/pre_run.sh`、`/sys_data/panel/**`、`/tmp`，
随时可恢复原厂系统。

当前版本：**0.14**

> 手机/电脑浏览器打开 `http://<笔屏显示的 IP>:8080` 即可管理笔（文件、音乐、OCR 无、商店、网易云、番茄钟、日程、设置、AI、应用、终端、OCL 表盘等）。

![桌面](screenshots/panel.png)

## 目录

- [功能特性](#功能特性)
- [快速开始](#快速开始)
- [刷入教程](docs/install-guide.md)
- [从源码构建](#从源码构建)
- [仓库结构](#仓库结构)
- [OCL 表盘扩展](#ocl-表盘扩展)
- [PPK / PAPP 插件与小组件](#ppk--papp-插件与小组件)
- [HTTP API](#http-api)
- [已知限制](#已知限制)
- [版本历史](#版本历史)
- [字体与致谢](#字体与致谢)
- [许可证](#许可证)

## 功能特性

### 桌面与界面
- **无边界主页**：整屏预生成毛玻璃壁纸（`wallpaper_blur.rgb565`，不实时模糊），左 70% 大号时钟、
  右栏电量/温度/中文天气 + 网页自定义内容；所有文字为抗锯齿 alpha 字形
- **应用页**：功能页与应用页合一的 4×2 卡片式统一启动器（HTML 混排文字 + 应用图标），左右滑动/点页码翻页，带 6 帧翻页动画
- **控制中心**：主页下滑，WiFi / 电筒 / 截图 / 锁定 / 待机 5 个带图标的 MD3 磁贴 + 亮度/音量滑条
- **小组件**：主页上滑进入（Xiangsu PenOS 组件协议，`PAPP_WIDGET_OUT` JSON），双击卡片打开应用、下滑返回
  已实测：单词卡「今日复习」、课程表（text/metric 布局）；`render=native` 组件（B 站、计算器）会被跳过
- **锁屏 / PIN**：锁屏页（大号时间与时钟页同款抗锯齿数字字体）、PIN 输入、轻触亮屏；10 秒无操作自动息屏（`auto_off`，可在网页/笔端设置开关）
- **字体**：默认 **HarmonyOS Sans SC Black** 抗锯齿字库（24px 界面字、16px 汉字 2.1 万字、ASCII、时钟大数字）；
  网页「设置 → 字体」可上传 `.ttf/.otf/.woff/.woff2`（浏览器栅格化为 PNF1 alpha 字库）并随时恢复默认
- **时钟颜色**：网页取色器设置 `clock_color`；时间显示为连写数字（如 `2235`，无冒号）
- **OCL 表盘**：主页时钟页与锁屏页可由 `.ocl` 扩展接管，支持预烘焙 RGB565 与内置 HTML/CSS/JS 引擎两种方式

- **锁屏时间**：与时钟页同款 HarmonyOS 抗锯齿大数字（`HHMM` 连写、白色 + 偏移阴影）
- **低电量提醒**：电量 <15% 且未充电时自动亮屏提示“电量低 请充电”
- **充电动画**：主页电量行左侧闪电图标（每秒交替琥珀黄色）
- **启动画面**：面板启动后显示约 1.2 秒 PENOS LITE + 作业帮词典笔D2 再进入桌面
- **WiFi 未连接提示**：主页右栏红色“WiFi 未连接”
- **笔端设置开关**：自动息屏、待机、锁屏、PIN 开/关（开启默认 1234，可在网页改）

- **附带 papps（5 个小应用）**：秒表、倒计时、单位换算、系统信息、日历；源码与构建在 `papps/`，
  安装包在 `papps/dist/*.papp`（详见 [papps/README.md](papps/README.md)），安装后出现在应用页（按 id 排序）

### 内置应用与工具
- **查词**：启动原厂词典 App；**原厂**：一键切回原厂桌面（不覆盖系统分区）
- **文件管理**：浏览/播放/上传/删除 `/sys_data/panel/media`（文件、音乐、图片、书籍、安装包）
- **音乐**：内置播放器（minimp3），支持 MP3 播放、切歌、列表
- **阅读**：TXT 阅读器（分页、进度记忆，网页上传自动转 UTF-8）
- **课程表 / 闹钟**：网页日程与笔端显示同步，到点亮屏提醒
- **番茄钟**：25/5 分钟专注/休息，网页与笔端同步
- **游戏**：2048、贪吃蛇、井字棋、骰子、猜拳、打地鼠
- **终端**：笔端命令执行（8 秒超时）
- **AI**：网页直连 DeepSeek，或同步到笔端提问（需填入 API Key）
- **网易云**：免登录搜索免费曲目下载到音乐库（VIP/版权曲不可播放）
- **商店**：Xiangsu 插件商店（安装/更新，绕过 minPanelVersion 限制）
- **应用管理**：笔端与网页均可查看已安装应用、打开/卸载、安装 `.ppk`/`.papp`/`.ocl`
- **系统工具**：截图、手电筒、FTP 服务器、亮/音量、截图组合键、恢复原厂

### 扩展能力
- **OCL 表盘扩展**：`docs/ocl-spec.md`（包格式、manifest、HTML/CSS/JS 引擎、API）
- **PPK/PAPP 插件规范 v2**：`docs/ppk-spec-v2.md`（manifest、生命周期、小组件协议、全部 API、设计约定）
- **小组件协议**：`docs/widget-protocol.md`
- **实时 HTML 引擎**：`oclrender`（QuickJS 2024-01-13 + LiteHTML 0.5 + gumbo，静态 musl armhf），
  可直接渲染 OCL 的 HTML/CSS/内联 JS 到 560×170，约 1 秒刷新一次
- **`.papp` SDK**：`sdk/`（C 头文件、示例、`pack.ps1` 打包脚本）

## 快速开始

### 方式一：使用发布包
1. 下载 `作业帮词典笔D2-penos-lite-0.13.zip`（包含 `penos-lite/` 源码/脚本/构建产物与 `tools/` 安装工具）；
   **完整图文步骤见 [刷入教程 docs/install-guide.md](docs/install-guide.md)**
2. Windows 连接笔（ADB 可用）后运行 `penos-lite\scripts\install.ps1`，或在开发机运行
   `tools\...` 内脚本；也可把 `penos-lite` 目录推送到笔的 `/tmp/penos-lite` 后执行
   `sh /tmp/penos-lite/install.sh`（末尾出现 `INSTALL_OK`）再 `adb reboot`；
3. 笔开机后进入 PenOS Lite；手机/电脑访问 `http://<笔屏 IP>:8080`。

> 安装脚本只写 `/data/pre_run.sh`、`/sys_data/panel/**`、`/tmp`，不改系统分区。

### 方式二：直接安装源码
在已配置好的环境中运行 `scripts/build.ps1` 生成 `build/panel` 等，再用 `scripts/package.ps1` 打包；
`scripts/install.ps1` 会通过 ADB 推送到笔。

## 从源码构建

### 依赖
- Windows PowerShell 5+ / PowerShell 7
- [Zig 0.17.1](https://ziglang.org/)（仓库 `tools/zig/zig-x86_64-windows-0.17.1/zig.exe`，或自行放入）
- Python 3 + Pillow + numpy（仅在重新生成字库/图标时需要）
- 生成 `oclrender` 时还需要 QuickJS 2024-01-13、LiteHTML 0.5（含 gumbo）源码（见 `tools/README.md`）

### 构建命令
```powershell
# 1. 面板 + 辅助程序（musl 静态 armhf）
powershell -NoProfile -ExecutionPolicy Bypass -File .\scripts\build.ps1
# 2. 打包发布 zip
powershell -NoProfile -ExecutionPolicy Bypass -File .\scripts\package.ps1
# 3. （可选）重新生成 HarmonyOS 抗锯齿字库（需要 HarmonyOS_Sans_SC_Black.ttf）
python tools\gen_harmony_fonts.py
python tools\gen_bigfont.py
# 4. （可选）构建 5 个 papp
powershell -NoProfile -ExecutionPolicy Bypass -File .\papps\build.ps1
# 5. （可选）重新构建 oclrender（需先准备第三方源码）
powershell -NoProfile -ExecutionPolicy Bypass -File .\tools\build_oclrender.ps1
```

## 仓库结构

```
papps/          5 个独立 papp（秒表/倒计时/单位换算/系统信息/日历）源码、icon 生成与 build.ps1
src/            panel.c（主面板，~9700 行）、cnfont/cjkfont/latin16/digfont/bigfont 字库头文件、font5x7、minimp3
web/index.html  手机/电脑网页端（单文件，MD3 sober 风格）
scripts/        build.ps1 / package.ps1 / install.ps1 / install-device.sh / pre_run.sh / ocl_install.sh / ppk_install.sh 等
sdk/            papp SDK（penos_sdk.h、example、pack.ps1）
docs/           ocl-spec.md、ppk-spec-v2.md、ppk-spec.md、widget-protocol.md
screenshots/    界面截图
papps/          5 个独立 papp（秒表/倒计时/单位换算/系统信息/日历）源码、icon 生成与 build.ps1
tools/          oclrender 源码（tools/oclrender/）与字库/构建脚本（第三方源码与 Zig 不入库，见 tools/README.md）
```

## OCL 表盘扩展

- `.ocl` = gzip tar：`manifest.json` +（`index.html`/CSS/JS 或 `face.rgb565`）
- `manifest.json` 字段：`id/version/name/target(clock|lock|both)/engine(bake|html)/overlay/live/entry`
- `engine:"html"`：由笔端 `oclrender` 实时渲染 HTML/CSS/JS（`penos.getClock()/getStatus()/getWeather()`
  桥接，`textContent/innerHTML/style` DOM 子集，`overlay:true` 时叠加面板实时时钟/日期/信息）
- `engine:"bake"`（默认）：网页 iframe 预览 + SVG `foreignObject` 烘焙为 560×170 RGB565（`face.rgb565`），
  面板直接贴图
- 安装/激活/烘焙 API 与完整字段说明见 **[docs/ocl-spec.md](docs/ocl-spec.md)**
- 网页入口：设置 → OCL 表盘（上传 `.ocl`、选择/预览、实时设为时钟/锁屏表盘、烘焙、取消）

## PPK / PAPP 插件与小组件

- `.ppk`（工具插件）安装到 `/sys_data/panel/ppk/<id>/<version>/`；`.papp`（桌面应用）安装到
  `/sys_data/panel/apps/<id>/<version>/`；支持 `install.sh` / `uninstall.sh` 钩子
- 小组件：manifest `widgets[]`，面板以 `PAPP_WIDGET_OUT` + `PAPP_WIDGET_ID` 运行可执行文件并读取 schema 1 JSON
  （支持 `text` 与 `metric` 布局）；0.13 只运行非 `native` 且当前页的组件
- 完整字段、权限、API、设计约定见 **[docs/ppk-spec-v2.md](docs/ppk-spec-v2.md)**
- 小组件开发细节见 **[docs/widget-protocol.md](docs/widget-protocol.md)**
- 旧版规范见 **[docs/ppk-spec.md](docs/ppk-spec.md)**

## HTTP API

面板内置 HTTP 服务（默认 8080，网页同源提供）。常用接口：

| 方法 | 路径 | 说明 |
| --- | --- | --- |
| GET | `/api/status` | 设备状态（version/view/电量/温度/auto_off/auto_lock/clock_color…） |
| POST | `/api/config` | brightness/volume/ai_key/ai_model/pin/standby/home_custom/auto_off/auto_lock/clock_color |
| GET/POST | `/api/files`、`/api/upload`、`/api/delete`、`/api/mkdir` | 文件管理（media 目录） |
| GET/POST | `/api/apps`、`/api/app/launch`、`/api/app/uninstall` | 应用列表/启动/卸载 |
| POST/GET | `/api/pack/install`、`/api/pack/status` | PPK/PAPP 安装与状态 |
| GET/POST | `/api/ocl`、`/api/ocl/upload`、`/api/ocl/install`、`/api/ocl/activate`、`/api/ocl/deactivate`、`/api/ocl/bake`、`/api/ocl/file` | OCL 表盘管理 |
| POST | `/api/font?kind=cn24\|cjk16`、`/api/font/delete` | 自定义 PNF1 抗锯齿字库上传/恢复 |
| POST | `/api/wallpaper`、`/api/screenshot`、`/api/flash`、`/api/lock`、`/api/term`、`/api/ui/reset`、`/api/ftp`、`/api/weather`、`/api/push`、`/api/mode` | 壁纸/截图/手电筒/锁定/终端/FTP/天气等 |

完整参数见 `docs/ppk-spec-v2.md` 第 5 节与 `docs/ocl-spec.md` 第 4 节。

## 已知限制

- **相机未接入**：厂商 `video_capture` 原始帧无 AE/AWB（过曝/偏色），`video_preview` 走 DRM overlay 无法从 fb 读取；
  自写 V4L2（`/dev/video3/4`）可 REQBUFS/STREAMON 但拿不到帧；需要继续逆向原厂 ISP/相机通路
- **OCR** 只在原厂 App / 词典 App 内，无命令行接口
- **设置模式临时 WiFi / 手机自动弹出 WebUI** 未实现：设备仅有 `udhcpd`，缺 `hostapd/dnsmasq/iw`，WiFi AP 模式未验证，captive portal 还需 DHCP/DNS/HTTP 重定向；当前仍用「同一 WiFi + 浏览器打开 http://IP:8080」
- **原厂早期开机画面** 位于 boot/splash 分区，面板不改系统分区，故无法替换；面板启动后的画面可定制
- **中文输入法** 未实现（笔端键盘仅英文；网页可中文输入并发送到笔端）
- **OCL HTML 引擎（0.13）**：不支持 img/背景图、border/圆角绘制、完整 flex/grid、CSS 动画、渐变、iframe/音视频；
  `setTimeout/setInterval` 为占位，DOM 仅常用子集；文字按 font-size 最近邻缩放；`oclrender` 约 4.8MB
- **小组件**：`render:native` 组件不执行；每页最多 4 个；超时 1.5 秒
- **商店**：商品数量取决于 Xiangsu 官方接口；**网易云** 免登录无法播放 VIP/版权曲目
- API Key 明文保存于 `/sys_data/panel/config/settings`，网页无登录认证，仅在可信 WiFi 使用
- 无 `hostapd/dnsmasq`，无法 AP 配网；原厂二进制/资源不在包内（依赖机器本身）

## 版本历史

| 版本 | 主要内容 |
| --- | --- |
| 0.1–0.3 | 基础面板、应用启动、文件/音乐/阅读、Xiangsu 商店安装器 |
| 0.4–0.6 | 网页液态玻璃→完整功能、网易云、番茄钟、日程/闹钟、图片查看、控制中心、PIN 锁、游戏、终端、`.ppk/.papp` 安装器与 SDK |
| 0.7 | 笔端应用管理、MD3 配色、Noto 字库、自定义字体上传、翻页时钟；相机未完成 |
| 0.8 | 主页双栏、预生成毛玻璃、小组件协议（Xiangsu 兼容）、应用抽屉 |
| 0.9 | 抗锯齿 alpha 字库（CN24/CJK16/Latin/数字）、应用页横向滑动、修复组件页闪 B 站 |
| 0.10 | 功能页+应用页合一 MD3E 大卡片、主页无边界大数字、小组件双击/下滑、自动息屏 |
| 0.11 | 应用页回卡片式、设置开关（息屏/待机/锁屏）、时钟颜色、页面内翻页动画 |
| 0.12 | OCL 表盘（时钟/锁屏）、PPK 规范 v2 |
| 0.13 | 内置 QuickJS+LiteHTML `oclrender`（OCL HTML/CSS/JS 实时渲染）、默认 HarmonyOS Sans SC Black 全 alpha 字库、时间去掉冒号连写、锁屏时间改用时钟页大数字字体、型号更名为作业帮词典笔D2、新增刷入教程 |
| 0.14 | MD3 设置页（chips/滑条/tonal 按钮）、控制中心新增设置磁贴、低电量提醒、充电动画、启动画面、WiFi 未连接红字、笔端 PIN 开关、5 个 papp（秒表/倒计时/单位换算/系统信息/日历）、单击唤醒屏幕 |

## 字体与致谢

- 默认字库由 **HarmonyOS Sans SC Black**（© Huawei）栅格化为 alpha 位图字库；请遵循该字体许可使用
- 0.7–0.12 字库基于 Noto Sans SC（SIL OFL）；网页自传字体由用户自行提供
- QuickJS（MIT）、LiteHTML（BSD-3）、gumbo-parser（Apache-2.0）、minimp3（CC0）、Xiangsu 应用协议归原作者
- 本项目与作业帮/联想/华为无关联，仅为个人学习与设备自定义用途

## 许可证

[MIT](LICENSE) © 2026 system:error
