# OCL 表盘扩展规范（v1）

OCL = **Open Clock / Lock face**。PenOS Lite 0.12 起，主页时钟页（view 0）与锁屏页（view 20）可以由
`.ocl` 扩展包接管，形式类似手表表盘：安装、切换、取消都在网页「设置 → OCL 表盘」或 HTTP API 完成。

## 1. 包格式

`.ocl` 是 **gzip 压缩的 tar**（`tar -czf name.ocl manifest.json index.html ...`），根目录必须有
`manifest.json`，且至少包含 `index.html` 或 `face.rgb565` 之一。

```
myface.ocl
├── manifest.json          # 必需
├── index.html             # 推荐：HTML/CSS/JS 表盘（560×170）
├── style.css / app.js     # 可选：被 index.html 引用
├── assets/...             # 可选：图片/字体等
└── face.rgb565            # 可选：预烘焙底图（560×170，RGB565 小端，190400 字节）
```

安装位置：`/sys_data/panel/ocl/<id>/<version>/`；安装结果写入 `/tmp/pen_ocl_status`
（`OK|id|version|target|name` 或 `FAIL|reason`）。

## 2. manifest.json

```json
{
  "format": "ocl",
  "id": "myclock",
  "version": "1.0.0",
  "name": "我的表盘",
  "author": "me",
  "target": "clock",
  "overlay": true,
  "entry": "index.html",
  "width": 560,
  "height": 170,
  "description": "说明文字"
}
```

| 字段 | 必填 | 说明 |
| --- | --- | --- |
| `format` | 否 | 建议固定 `"ocl"` |
| `id` | 是 | `[A-Za-z0-9._-]+`，不能含 `/..` |
| `version` | 是 | 同上，例如 `1.0.0` |
| `name` | 否 | 显示名 |
| `target` | 否 | `clock`（默认）｜`lock`｜`both`。`clock` 只能设为时钟表盘，`lock` 只能设为锁屏表盘，`both` 都可以 |
| `overlay` | 否 | `true`（默认）：面板在表盘底图上继续叠加时间/日期/电量/天气/自定义内容；`false`：表盘图片即为完整画面（HTML 烘焙时把时间也画进去，刷新前为静态） |
| `entry` | 否 | HTML 入口，默认 `index.html` |
| `width`/`height` | 否 | 固定 560×170（当前屏幕） |
| `description` | 否 | 说明 |

## 3. HTML / CSS / JS 内容

`index.html` 是标准的网页内容，画布固定 **560×170**（与笔屏一致，建议 `html,body{margin:0;width:560px;height:170px;overflow:hidden}`）。
支持：

- **HTML**：任意标签、内联样式、SVG
- **CSS**：内联 `<style>`、外链同目录 CSS（通过 `/api/ocl/file` 访问，限制在表盘目录内）
- **JS**：标准浏览器 JS；可以直接读取时间（`new Date()`）、绘制 canvas、做动画（仅网页预览里实时动）
- **资源**：同包内的相对路径图片/字体等（如 `assets/bg.png`）

### 渲染方式（重要）

笔端面板没有浏览器内核，不能直接在 560×170 屏上跑 HTML/JS。流程是：

1. **预览**：网页「OCL 表盘」里用 560×170 的 iframe 加载
   `GET /api/ocl/file?id=<id>&ver=<ver>&path=<entry>`，实时执行 HTML/CSS/JS；
2. **烘焙**：点「烘焙并设为时钟/锁屏表盘」时，浏览器把 iframe 当前 DOM + `<style>` 序列化，
   用 SVG `foreignObject` 画到 560×170 canvas，再转成 **RGB565 小端**（190400 字节）上传
   `POST /api/ocl/bake?target=clock&rel=<id>/<ver>`，写入表盘目录 `face.rgb565`；
3. **激活**：`POST /api/ocl/activate?target=clock&rel=<id>/<ver>` 后，面板把 `face.rgb565` 画到屏幕，
   `overlay=true` 时继续叠加实时时钟/日期/信息（`overlay=false` 时只显示底图）。

因此 JS 的动态时间在笔端不会实时跑（烘焙那一刻定格）；要实时时间请用 `overlay: true`
（面板的实时大数字/日期/信息会画在 HTML 设计的底图上，颜色取 `clock_color`）。
也可以直接把预生成的 `face.rgb565` 放进 `.ocl`，不提供 `index.html`。

## 4. HTTP API

| 方法/路径 | 说明 |
| --- | --- |
| `GET /api/ocl` | 列表：`{"ok":true,"clock":"<id>/<ver>","lock":"<id>/<ver>","faces":[{"id","ver","name","target","overlay","has_html","has_face","clock_active","lock_active"}]}` |
| `POST /api/ocl/upload?name=x.ocl` | 原始请求体即 `.ocl` 文件，保存到 `media/packages/x.ocl` 并自动安装 |
| `POST /api/ocl/install?file=x.ocl` | 安装 `media/packages/x.ocl`（先上传到 packages） |
| `POST /api/ocl/activate?target=clock\|lock&rel=<id>/<ver>` | 设为时钟/锁屏表盘（校验 target 与 manifest 匹配） |
| `POST /api/ocl/deactivate?target=clock\|lock` | 取消，恢复默认样式 |
| `POST /api/ocl/bake?target=&rel=<id>/<ver>` | 原始请求体 190400 字节 RGB565 → 覆盖 `face.rgb565` |
| `GET /api/ocl/file?id=&ver=&path=` | 读取表盘目录内文件（用于 iframe 预览/CSS/JS/图片），禁止 `..` |

## 5. 示例：最小时钟表盘

`manifest.json`：

```json
{"format":"ocl","id":"demo","version":"1.0.0","name":"Demo","target":"clock","overlay":true}
```

`index.html`：

```html
<!doctype html><html><head><meta charset="utf-8"><style>
html,body{margin:0;width:560px;height:170px;overflow:hidden;background:#1d1b20}
.bg{position:absolute;inset:0;background:linear-gradient(135deg,#21005d,#6750a4 60%,#ffb4ab);opacity:.55}
</style></head><body><div class="bg"></div></body></html>
```

打包：

```sh
tar -czf demo-1.0.0.ocl manifest.json index.html
```

## 6. 校验与限制

- `id` / `version` 只允许 `[A-Za-z0-9._-]`，不接受 `..`、绝对路径
- 单个表盘目录就是沙箱：`/api/ocl/file` 只读 `ocl/<id>/<ver>/` 下的文件
- `face.rgb565` 必须恰好 560×170×2 字节
- 烘焙只覆盖当前可见的 HTML/CSS（外链跨域资源、复杂 JS 动画、WebGL 不会进入笔端底图）
- 开启 `overlay: true` 时时钟大数字颜色由 `clock_color` 控制（网页设置可改）

## 7. 内置轻量渲染引擎（v2 / 0.13 已实现，A 路线）

> 状态：0.13 已实现。面板内置 `oclrender`（QuickJS 2024-01-13 + LiteHTML 0.5 + gumbo，静态 musl armhf，约 4.8MB），
> 由 `manifest.engine` 选择渲染方式；`engine=bake`（默认）仍走烘焙 RGB565 方式（§3）。

### manifest 新增字段

| 字段 | 值 | 说明 |
| --- | --- | --- |
| `engine` | `bake`（默认，0.12 兼容）｜`html` | `html`：面板用内置引擎直接渲染 `entry` 指向的 HTML；`bake`：用 `face.rgb565` 底图 |
| `live` | `true`/`false` | `html` 引擎下是否约每秒重绘（默认 true）；`false` 只在进入/激活时渲染一次 |

### 引擎能力约定

- JS：QuickJS（ES2020 子集），非阻塞定时器 `setTimeout/setInterval`，每次重绘前执行一次事件循环；
- DOM：`document.getElementById/querySelector/querySelectorAll`、`innerHTML/textContent`、`style.*`、
  `addEventListener`；`window.innerWidth/Height` 固定 560/170；`console.log` 写入面板日志；
- CSS（0.13 实际实现）：块/行内布局、`position:absolute`、width/height/left/top/margin/padding、
  `color`、`background-color`、`font-size`、`font-weight`、`text-align`、`display`、overflow 裁剪（litehtml 0.5 基础能力）；
  **暂不支持**：图片（img/background-image 被忽略）、border/border-radius 绘制、flex/grid 完整语义、
  CSS 动画/滤镜/渐变、WebGL、iframe、音视频；文字用面板内置 16px 抗锯齿字形按 font-size 最近邻缩放；
- 渲染目标：560×170 RGB565 帧缓冲，由面板每帧把 LiteHTML 布局结果画到 fb；字体用面板内置
  Noto 抗锯齿字库；
- 与面板数据桥（JS 全局对象 `penos`）：
  - `penos.getClock()` → `{hour,min,sec,date,weekday}`（实时）
  - `penos.getStatus()` → `{battery,charging,temp,weather,custom}`（来自面板环境变量 `PENOS_BATTERY/CHARGING/TEMP/WEATHER/CUSTOM`）
  - `penos.getWeather()` → 同 getStatus 的天气字段
  - `penos.getConfig('clock_color'|'home_custom')`；`setConfig/openApp/redraw` 目前为占位（no-op）
- DOM（0.13 实际实现）：`document.getElementById(id)` 支持 `textContent`、`innerHTML`、`style.cssText`
  及 `style.color/backgroundColor/fontSize/textAlign/fontWeight/display/opacity/letterSpacing`；
  脚本执行后把修改写回 HTML 再交给 LiteHTML 渲染；`setTimeout/setInterval` 为占位（每次刷新重新执行脚本，约 1 秒一次）
- 安全：OCL 包内路径只能访问自身目录；JS 无文件/网络系统调用（引擎不暴露 `std`/`os` 模块）；
  渲染超时 500ms/帧，连续超时自动降级为 `face.rgb565` 静态图；
- 降级顺序：`engine=html` 渲染失败 → 使用包内 `face.rgb565`（若有）→ 面板默认时钟；
- 运行方式：面板调用 `sys_data/panel/oclrender <face_dir> <entry> <out.rgb565>`（`timeout 1` 秒），
  输出 560×170 RGB565 到 `/tmp/pen_ocl_frame.rgb565`；时钟页（overlay 叠加）与锁屏页（底图）使用该帧；
  `engine=html` 的激活不要求预烘焙 `face.rgb565`；渲染失败自动回退到默认样式/已有 `face.rgb565`。
- 构建脚本：`tools/build_oclrender.ps1`（zig cc/c++，`arm-linux-musleabi` 静态，strip 后约 4.8MB）。

