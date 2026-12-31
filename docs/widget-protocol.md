# 小组件协议（Xiangsu PenOS 兼容）

PenOS Lite 0.8 起在主页上滑的小组件页（view 29）里运行已安装应用的 `widgets`。
协议与 Xiangsu PenOS 一致：应用在 `manifest.json` 声明 `widgets` 数组，每个组件用
环境变量 `PAPP_WIDGET_OUT` 指定输出 JSON 文件，`PAPP_WIDGET_ID` 为组件 id（可选）。

## manifest.json 示例

```json
{
  "id": "wordcard",
  "version": "1.0.2",
  "widgets": [
    {
      "id": "today",
      "name": "今日复习",
      "render": "native",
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

`entry` 是可执行文件，路径相对 `apps/<id>/<version>/`（如 `widgets/today`）。

> 0.9 起只运行 `render` 不是 `native`（即 `declarative` 或未声明）的组件，并且只启动当前页的组件；
> `native` 组件（如 B 站 `hot`、计算器 `quick`）会被跳过，避免原生绘制干扰画面。
面板最多同时运行 8 个组件、每页显示 4 个；组件进程超时 1.5 秒会被杀掉。

## 输出 JSON（schema 1）

```json
{
  "schema": 1,
  "layout": "metric",
  "title": "今日复习",
  "icon": "book",
  "value": "20",
  "unit": "词",
  "subtitle": "还剩 10 词 · 连续 3 天",
  "progress": { "current": 20, "total": 30 },
  "footer": "点卡片打开单词卡",
  "accent": "orange"
}
```

支持两种 `layout`：

| layout | 字段 | 渲染 |
| --- | --- | --- |
| `text` | `title`, `body`/`text`, `subtitle`, `footer`, `accent` | 标题（灰）+ 正文 + 副标题（灰） |
| `metric` | `title`, `value`, `unit`, `subtitle`, `progress.current/total`, `accent` | 标题 + 大号数值 + 单位 + 副标题 + 进度条 |

`accent` 可选：`orange` `blue` `green` `purple` `red` `teal` `pink` `yellow` `indigo`（默认紫色）。
卡片左侧显示 accent 色条；点击卡片打开对应应用（`tap: open` 语义）。
`schema`/`layout` 缺失或输出不是 JSON 时卡片显示“暂不可用”。

## 运行方式（面板内部）

1. 扫描 `/sys_data/panel/apps/<id>/manifest.json` 的 `widgets`，校验 `entry` 可执行；
2. fork + exec `<app>/<version>/<entry>`，环境变量：
   - `PAPP_WIDGET_OUT=/tmp/pen_w<N>.json`
   - `PAPP_WIDGET_ID=<widget id>`
3. 超时 1.5s 杀进程；读取输出 JSON，在小组件页按 `layout` 渲染；
4. 点击卡片 `launch_app_id(app_id)` 打开该应用。
