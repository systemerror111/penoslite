# PPK / PAPP 插件规范（v2，PenOS Lite 0.12）

> 本文在原 `docs/ppk-spec.md` 基础上补充 0.12 的 API、生命周期、权限和设计约定；原规范中的包格式仍然有效。

## 1. 包格式

`.ppk` / `.papp` 均为 **gzip 压缩 tar**。

```
插件包
├── manifest.json        # 必需
├── payload/             # .ppk：插件文件；.papp：必须有 payload/app（可执行文件）+ payload/icon.rgb
├── install.sh           # 可选：安装钩子（.ppk）
├── uninstall.sh         # 可选：卸载钩子（.ppk）
└── widgets/<entry>      # 可选：小组件可执行文件（.papp / .ppk 均可声明）
```

`.ppk` 安装到 `/sys_data/panel/ppk/<id>/<version>/`，`.papp` 安装到
`/sys_data/panel/apps/<id>/<version>/`（`apps/<id>/current` 记录当前版本，`apps/<id>/data/` 持久数据）。

## 2. manifest.json（0.12 字段）

```json
{
  "format": "ppk",
  "id": "hello",
  "version": "1.0.0",
  "name": "Hello",
  "author": "me",
  "description": "示例插件",
  "entry": "app",
  "icon": "icon.rgb",
  "target": "panel",
  "min_os": "0.10",
  "permissions": ["storage", "network", "widgets", "clock", "ftp"],
  "widgets": [
    {
      "id": "today",
      "name": "今日复习",
      "render": "declarative",
      "entry": "widgets/today",
      "span": "half",
      "refreshSec": 3600,
      "timeoutMs": 1200,
      "requiresNetwork": false,
      "tap": "open"
    }
  ]
}
```

| 字段 | 说明 |
| --- | --- |
| `format` | `ppk` / `papp` / `ocl` |
| `id` | `[A-Za-z0-9._-]+`，全局唯一 |
| `version` | `[A-Za-z0-9._-]+`，可多版本并存 |
| `name`/`author`/`description` | 展示信息 |
| `entry` | 可执行文件相对路径（.papp 默认 `app`） |
| `icon` | 96×96 RGB565 图标（`payload/icon.rgb`），缺省用默认图标 |
| `target` | `panel`（面板工具）/ `app`（桌面应用）；旧包按有无 `payload/app` 推断 |
| `min_os` | 最低 PenOS Lite 版本（提示用） |
| `permissions` | 声明式权限：`storage`（读写 `/sys_data/panel`）、`network`、`widgets`、`clock`（OCL 表盘）、`ftp`、`exec`（启动子进程） |
| `widgets` | 小组件数组，见 §4 |

## 3. 安装/卸载生命周期

1. 上传：`POST /api/upload?dir=packages`（原始或表单方式上传到 `media/packages/`）；
2. 安装：`POST /api/pack/install?file=<name>`（面板调用 `ppk_install.sh`），或笔端应用管理/文件管理/网页应用页触发；
3. 状态：`GET /api/pack/status` 返回 `OK|id|version|msg` / `FAIL|...` / `RUNNING|...`（`/tmp/pen_pack_status`）；
4. 安装钩子：`.ppk` 若有 `install.sh`，以
   `PENOS_ROOT=/sys_data/panel PPK_DIR=<dir> PPK_ID=<id> PPK_VERSION=<ver> sh install.sh` 执行（工作目录为解包目录）；
5. 卸载：网页/笔端应用管理调用 `POST /api/app/uninstall?id=`（删除 `apps/<id>` 及数据，若为 papp）或删除 `ppk/<id>`；
   有 `uninstall.sh` 时先执行（环境变量同上）。

环境变量（所有钩子和可执行文件）：`PENOS_ROOT=/sys_data/panel`、`PPK_DIR`、`PPK_ID`、`PPK_VERSION`、
`PATH=/sys_data/panel/bin:/usr/bin:/bin:/sbin:/usr/sbin`。

## 4. 小组件协议（0.12）

- 面板扫描已安装应用 `manifest.json` 的 `widgets` 数组；
- **只运行 `render` 不是 `native`（即 `declarative` 或省略）的组件**，`native` 组件（B 站 `hot`、计算器 `quick` 等）会被跳过；
- 只启动**当前页**的组件（每页 4 个），翻页时刷新；
- 运行方式：fork + exec `<app>/<version>/<entry>`，环境变量
  `PAPP_WIDGET_OUT=/tmp/pen_w<N>.json`、`PAPP_WIDGET_ID=<widget id>`，1.5 秒超时强杀；
- 输出 JSON（schema 1），支持 `text` 与 `metric` 两种 `layout`：

```json
{"schema":1,"layout":"metric","title":"今日复习","icon":"book","value":"20","unit":"词",
 "subtitle":"还剩 10 词 · 连续 3 天","progress":{"current":20,"total":30},
 "footer":"点卡片打开单词卡","accent":"orange"}
```

`text` 布局字段：`title`、`body`/`text`、`subtitle`、`footer`、`accent`；
`metric` 布局字段：`title`、`value`、`unit`、`subtitle`、`progress{current,total}`、`accent`、`footer`。
`accent` 可选：`orange blue green purple red teal pink yellow indigo`（默认紫）。
小组件页：主页上滑打开，**双击卡片打开对应应用**，下滑返回主页。

## 5. 插件可用的 HTTP API（0.12）

| 分类 | API |
| --- | --- |
| 状态/配置 | `GET /api/status`、`POST /api/config`（brightness/volume/ai_key/ai_model/pin/standby/clock_flip/home_custom/auto_off/auto_lock/clock_color） |
| 文件 | `GET /api/files?dir=`、`POST /api/upload?dir=`、`POST /api/delete`、`POST /api/mkdir` |
| 应用 | `GET /api/apps`、`POST /api/app/launch?id=`、`POST /api/app/uninstall?id=`、`POST /api/pack/install?file=`、`GET /api/pack/status` |
| 表盘 OCL | `GET /api/ocl`、`POST /api/ocl/upload?name=`、`POST /api/ocl/install?file=`、`POST /api/ocl/activate?target=&rel=`、`POST /api/ocl/deactivate?target=`、`POST /api/ocl/bake?target=&rel=`、`GET /api/ocl/file?id=&ver=&path=` |
| 字体 | `POST /api/font?kind=cn24\|cjk16`、`POST /api/font/delete`（PNF1 抗锯齿格式） |
| 壁纸 | `POST /api/wallpaper`（560×170 RGB565，190400 字节）、`POST /api/wallpaper?clear=1` |
| 系统 | `POST /api/screenshot`、`POST /api/flash`、`GET/POST /api/ftp`、`POST /api/lock`、`POST /api/ui/reset` |
| 终端 | `POST /api/term`（命令，8 秒超时） |
| 其他 | `GET/POST /api/weather`、`POST /api/push`、`POST /api/poweroff`、`POST /api/mode?value=stock` |

返回约定：成功 `{"ok":true,...}`，失败 HTTP 4xx/5xx + `{"error":"..."}`；所有上传接口都限制大小
（字体/表盘/壁纸按 body 长度校验；普通 POST 64KB 上限）。

## 6. 设计约定（重要）

- **触摸**：面板与插件共享触摸设备；插件前台运行时由插件接管，面板通过 `app_input_release` 释放/接管输入；
- **屏幕**：逻辑 560×170，物理 170×560 RGB565；请按 560×170 设计界面；颜色使用 RGB565 能表示的颜色；
- **字体**：默认 Noto Sans SC 抗锯齿 alpha 字库；自定义字体通过 PNF1 上传（cn24 580B/字、cjk16 132B/字）；
- **动效**：界面切换动画由面板负责（6 帧滑动），插件无需自己绘制转场；
- **壁纸/毛玻璃**：面板背景使用预生成模糊壁纸 `wallpaper_blur.rgb565`，插件界面如需透明叠加请用 alpha 混合；
- **频率**：小组件 `refreshSec` 为建议刷新间隔，面板仅在进入小组件页/翻页时运行组件；避免在组件里做长任务（超时 1.5s）；
- **权限**：声明 `permissions` 便于用户理解，但当前版本不做强制隔离（面板与插件同 UID root），请勿在插件中读取无关用户数据或修改系统分区；
- **持久化**：应用数据放 `/sys_data/panel/apps/<id>/data/`，插件配置放 `/sys_data/panel/ppk/<id>/<version>/` 或 `config/`；
- **恢复原厂**：面板只写 `/data/pre_run.sh`、`/sys_data/panel/**`、`/tmp`；卸载/恢复原厂脚本见网页「系统」页。
