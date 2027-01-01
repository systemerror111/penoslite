# PenOS papps（词典笔小应用）

10 个独立 papp 应用，可直接安装到 **作业帮词典笔D2**（PenOS Lite 0.14+）。
所有界面按 560×170 屏幕设计，使用与面板相同的 HarmonyOS Sans SC Black 抗锯齿字体（中文 24px `cnfont.h`、ASCII `latin16.h`、大数字 `digfont.h`），
纯静态 musl armhf 可执行文件，无第三方依赖。

## 包含的应用

| 应用 | id | 功能 |
| --- | --- | --- |
| **秒表** | `stopwatch` | 毫秒级计时（`MM:SS.cc`）、开始/暂停、单圈（显示上一圈/圈数）、重置 |
| **倒计时** | `timer` | 预设 1/3/5/10/25 分钟，开始/暂停/重置，到点闪屏 + aplay 响铃 |
| **单位换算** | `unitconvert` | 长度（厘米⇄英寸）、重量（千克⇄磅）、温度（摄氏度⇄华氏度），屏幕数字键盘、清空/退格/类别/交换 |
| **系统信息** | `sysinfo` | 电量与充电动画点、温度、运行时间、内存已用/总量、/sys_data 存储占用、IP:端口、型号/版本 |
| **日历** | `calendar` | 月历视图（周日~周六），今天高亮，`<` `>` 翻月、「今天」回到本月 |
| **世界时钟** | `worldclock` | 北京/东京/伦敦/纽约实时时间 + UTC 偏移 |
| **节拍器** | `metronome` | 40-240 BPM（±5）、开始/停止、四拍指示灯、aplay 滴答声 |
| **习惯打卡** | `habits` | 喝水/阅读/运动/早起，点 + 加、点数字减，按日期保存到 `apps/habits/data/habits.txt` |
| **进制转换** | `baseconv` | 十进制输入，实时显示 HEX / BIN，屏幕数字键盘（清空/退格） |
| **画板** | `sketch` | 触屏自由涂鸦，5 色（黑/紫/红/绿/蓝）、清空 |

交互：左上角「返回」或笔的返回键（event3 code 115）退出，回到面板桌面。
每个应用启动时直接绘制 `/dev/fb0`（与面板相同的旋转映射），退出后由面板重绘。

## 截图

| 秒表 | 单位换算 | 日历 |
| --- | --- | --- |
| ![秒表](../screenshots/papp_stopwatch.png) | ![换算](../screenshots/papp_convert.png) | ![日历](../screenshots/papp_calendar.png) |

| 世界时钟 | 习惯打卡 | 进制转换 | 画板 |
| --- | --- | --- | --- |
| ![世界时钟](../screenshots/papp_worldclock.png) | ![习惯打卡](../screenshots/papp_habits.png) | ![进制转换](../screenshots/papp_baseconv.png) | ![画板](../screenshots/papp_sketch.png) |

## 安装

把 `dist/*.papp` 拷到笔的 `/sys_data/panel/media/packages/`（网页「文件 → 上传」或 ADB），然后：

- 笔端：应用页 →「管理」→「安装包」→ 选择对应 `.papp` → 安装；
- 或 API：`POST /api/pack/install?name=stopwatch-1.0.0.papp`（注意参数是 `name`）；
- 或 ADB：`sh /sys_data/panel/ppk_install.sh /sys_data/panel/media/packages/stopwatch-1.0.0.papp`。

安装后立即出现在应用页（按 id 排序）。

## 目录结构

```
papps/
├── common/papp_ui.h      公共 UI 库：fb 打开/旋转映射、alpha 字体、圆角/圆、按钮、触摸+返回键输入、提示音 WAV+aplay
├── stopwatch/main.c + manifest.json
├── timer/main.c + manifest.json
├── unitconvert/main.c + manifest.json
├── sysinfo/main.c + manifest.json
├── calendar/main.c + manifest.json
├── worldclock/main.c + manifest.json
├── metronome/main.c + manifest.json
├── habits/main.c + manifest.json
├── baseconv/main.c + manifest.json
├── sketch/main.c + manifest.json
├── icons.py              生成 96×96 RGB565 icon.rgb
├── build.ps1             编译 + 生成图标 + 打包 dist/<id>-1.0.0.papp
├── build/                构建中间文件（已 .gitignore）
└── dist/                 生成的 .papp 包
```

## 构建

```powershell
powershell -NoProfile -ExecutionPolicy Bypass -File .\penos-lite\papps\build.ps1
```

依赖：Zig 0.17.1（`tools\zig\zig-x86_64-windows-0.17.1\zig.exe`）、Python 3 + Pillow（仅生成图标）。
编译命令：`zig cc -target arm-linux-musleabi -O2 -static -I penos-lite\sdk -o payload/app main.c`。

## 开发新应用

1. 复制任一应用目录，改 `manifest.json`（`id`、`name`、`version`、`summary` 等）；
2. `main.c` 里 `#include "../common/papp_ui.h"`，按：

```c
int main(void) {
    if (pui_app_begin() != 0) return 1;       // 打开 /dev/fb0 + 触摸/按键
    while (!pui_back) {                       // 返回键退出
        int tx, ty;
        if (pui_poll(&tx, &ty)) {             // 处理一次点击
            if (pui_back_hit(tx, ty)) break;
            /* 命中测试 + 状态更新 */
        }
        pui_bg();
        pui_topbar("标题");
        pui_text24(100, 60, "你好 PenOS", COL_TEXT);
        pui_btn(100, 120, 160, 36, "开始", COL_PRIMARY, COL_ON_PRIMARY, 1);
        pui_flush();                          // msync 到屏幕
        pui_sleep(40);                        // ~25 fps
    }
    pui_app_end();
    return 0;
}
```

3. 在 `build.ps1` 的 `$apps` 中加入 id，运行构建得到 `.papp`。

### papp_ui.h 常用 API

- 绘图：`pui_fill`、`pui_rrect`、`pui_disc`、`pui_line`、`pui_bg`、`pui_flush`
- 文字：`pui_text24` / `pui_text24_w` / `pui_text24_center`（中文 24px + ASCII 15px 混排）、
  `pui_text16` / `pui_text16_w` / `pui_text16_center`（中文缩 16px + ASCII 10px）
- 大数字：`pui_digits(x, y, "12:34", cell_h, color)`（支持 `:` `.` 空格）、`pui_digits_w`
- 按钮：`pui_btn(x, y, w, h, label, fill, fg, big)`（big=1 用 24px 文字，0 用 16px）
- 顶栏：`pui_topbar(title)` + `pui_back_hit(tx, ty)`
- 输入：`pui_poll(&tx, &ty)`（触摸点击返回 1）、`pui_back`（返回键）、`pui_pen`（笔尖键）
- 提示音：`pui_alarm_async()`（3 声 1.4kHz）、`pui_tick_async()`（30ms 简短节拍声）
- 颜色：`COL_BG`、`COL_CARD`、`COL_PRIMARY`、`COL_ON_PRIMARY`、`COL_PRIMARY_CONTAINER`、`COL_SECONDARY_CONTAINER`、`COL_TEXT`、`COL_MUTED`、`COL_DANGER`、`COL_GREEN`、`COL_AMBER`
- 注意：papp 运行时面板已释放输入抓取；不要调用面板内部函数；`pui_open_fb` 假设 16bpp RGB565（当前设备 170×560 物理旋转）。

## 与面板的约定

- manifest：`"format":"papp"`, `"entry":"app"`, `"icon":"icon.rgb"`，`minPanelVersion: "0.14.0"`；
- 图标 `icon.rgb` 为 96×96 RGB565 小端 raw（面板按 24×24 采样显示）；
- 包内结构：`manifest.json` + `payload/app` + `payload/icon.rgb`；
- 退出由面板接管，应用不要自行重启面板。
