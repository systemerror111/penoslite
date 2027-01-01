# 作业帮词典笔D2 · PenOS Lite 0.14

**作业帮词典笔D2**（LomboTech N7，armv7l，glibc 2.25 armhf）的轻量第三方面板。
不刷 bootloader、不碰系统分区；只写 `/data/pre_run.sh`、`/sys_data/panel/**` 和 `/tmp`。

当前版本：**0.14**（刷入教程见 `docs/install-guide.md`）

手机浏览器（手机和笔在同一 WiFi）：

```
http://<笔屏首页显示的 IP>:8080
```

## 已实现

## 双源应用商店（xs源 + GitHub源）

- 翔速源：`https://xiangsudev.cn/plugin-center/api/pen_apps.json`
- **GitHub源**：`https://raw.githubusercontent.com/systemerror111/penoslite/store/xs.json`
  （本仓库 `store` 分支；笔端经 `ghproxy.net` 镜像拉取，失败自动回退 `gh-proxy.com` / raw；当前含 10 个 papp）
- 笔端商店与网页商店合并显示两个源，每行带 `翔速` / `GitHub` 来源标签，状态栏显示两源数量；网页「应用 → 应用顺序」可 ↑↓ 排列笔端应用页顺序并保存；
- 安装包仍由笔端下载并校验 SHA-256；网页 `/api/store` 返回每个应用的 `source` 与 `sources` 数量；
- 发布方法见 `docs/store-source.md`；`store` 分支内容由 `tools/make_store_branch.py` 生成。

## 附带 papps（10 个小应用）

秒表、倒计时、单位换算、系统信息、日历、世界时钟、节拍器、习惯打卡、进制转换、画板（独立 papp，安装在 `/sys_data/panel/apps/<id>/1.0.0/`）。
源码/构建：`papps/`；安装包：`papps/dist/*.papp`；说明见 `papps/README.md`。
构建：`powershell -File papps\build.ps1`；安装后出现在应用页第 3/4、4/4 页。


### 笔端桌面
- 时钟页 + 应用页；上下/左右滑动切换
- 首页 4×2：查词、音乐、原厂、文件 / 设置、商店、游戏、应用
- **应用页自动扫描 `/sys_data/panel/apps/` 下已安装的 App**（图标取 `icon.rgb`，
  名称取 `manifest.json`），按 id 排序、每页 8 个（4×2），超出一页可上下滑动或点 `1/2` 翻页；
  末尾固定放 游戏、重启、AI、番茄钟
- 商店安装/更新完成后自动重新扫描，新 App 无需改代码就会出现在应用页
- 浅蓝色主题、可上传壁纸（560×170，自动 RGB565）
- 时钟页底部显示网页地址

### 应用商店（Xiangsu 接口，自建安装器）
- 商店接口：`https://xiangsudev.cn/plugin-center/api/pen_apps.json`、`/pen_app/<id>.json`、
  `/pen_apps/download/<id>/<version>`、`/pen_apps/icon/<id>/<version>`
- `store_get`（OpenSSL 1.1）负责 HTTPS GET；原机 BusyBox wget 的 TLS 握手会失败
- 列表页显示名称、版本、大小、简介；已安装显示“已安装”，旧版本显示“更新”，未安装显示“安装”
- 安装流程：笔端直接下载 `.papp` → 校验 SHA-256 → 解包 → 校验 manifest 的 id/version →
  原子安装到 `/sys_data/panel/apps/<id>/<version>/`（app、icon、widgets、manifest、current）
- 绕过原厂 `panel.xiangsu app install` 的 `minPanelVersion` 限制（原厂面板 0.6.0，
  商店里的 B站 1.4.1 要求 0.7.0）；应用启动时 `PANEL_VERSION=0.7.0`
- 安装状态写入 `/tmp/pen_store_status`，笔端和网页都会轮询显示“下载中/安装中/完成/失败”
- 网页商店页可刷新、安装、更新，和笔端状态同步

### Xiangsu 应用的触摸/按键
- 启动 Xiangsu App 时，面板释放触摸与侧键（`EVIOCGRAB` 解除），App 独占触摸、
  返回键（115）和扫描键（106）；面板不再抢侧键，App 内部返回/滑动正常
- 隐藏的原厂 App 仍被 `libhidefb.so` 拦截输入读取（`/tmp/stock_input_enabled` 保持 0），
  后台不会响应触摸
- App 自行退出或面板停止 App 后，立即重新抓取触摸与侧键
- 兜底：网页“系统 → 关闭前台应用”可强制结束当前 App

### 番茄钟
- 首页 → 应用 → 番茄钟；专注 25 分钟 / 休息 5 分钟
- 开始/暂停、重置、切换专注/休息；进度条与大号倒计时
- 时间到自动切换下一阶段并提示；网页番茄钟页与笔端同步

### TXT 阅读器 + 课程表 / 闹钟
- **阅读**：应用 → 阅读，列出 `/sys_data/panel/media/books/*.txt`，每页 3 本；
  点开进入阅读页（6 行 × 31 字/行），左右滑动/点两侧/点“上一页/下一页”翻页，
  正文区加暖白半透明蒙版，壁纸背景下也清晰；记住每本书的页码（`config/reading`）；
  网页“文件 → 书籍”上传 TXT 时自动把 GBK/UTF-8 转成 UTF-8
- **课程表 / 闹钟**：应用 → 课程表；网页“日程”添加课程（周一~周日 + 时间 + 名称）和闹钟
  （时间 + 名称，可开关/删除），数据存 `config/schedule`；笔端按今天星期+时间显示当天课程和
  已开启的闹钟；到点亮屏提示并播放提示音（面板生成 2 秒提示音 WAV，经 aplay 播放）

### 0.14 新增
- 低电量提醒：电量 <15% 且未充电时自动亮屏提示“电量低 请充电”（充电或回到 18% 以上后重新武装）
- 充电动画：主页电量行左侧显示闪电图标（每秒交替琥珀黄色）
- 启动画面：面板启动后显示约 1.2 秒 PENOS LITE + 作业帮词典笔D2 启动画面再进入桌面
- WiFi 未连接时主页右栏显示红色“WiFi 未连接”
- 笔端设置页新增 PIN 开/关胶囊：关闭清空 PIN；开启默认设为 1234（可在网页改）
- 控制中心新增“设置”磁贴（6 个 82px 磁贴）

### 0.13 新增：OCL 内置 HTML/CSS/JS 渲染引擎（A 路线）
- 新增 `oclrender`（静态 armhf musl，QuickJS 2024-01-13 + LiteHTML 0.5 + gumbo，约 4.8MB）：
  直接在笔端渲染 OCL 的 `index.html`（HTML/CSS + 内联 JS）到 560×170 RGB565，约 1 秒刷新一次
- OCL manifest 支持 `engine:"html"`（实时渲染，不要求烘焙）与 `engine:"bake"`（兼容旧方式）；
  `overlay:true` 时面板继续叠加实时时钟/日期/信息；`live:false` 只渲染一次
- JS 桥：`penos.getClock()/getStatus()/getWeather()/getConfig()`；DOM 支持 `getElementById` 的
  textContent/innerHTML/style（常用样式属性）；错误/超时自动回退默认样式
- 网页「设置 → OCL 表盘」新增「实时设为时钟/锁屏表盘（HTML 引擎）」按钮；规范见 `docs/ocl-spec.md` §7
- 实测：`20:10 20:10 测试中文渲染 ABC 123` HTML 测试页在笔端渲染成功（背景色/色块/文字/JS 时间/中文日期）
- 限制：暂不支持图片、border/圆角绘制、flex/grid 完整语义、CSS 动画；文字按 font-size 最近邻缩放

### 0.12 新增：OCL 表盘扩展（时钟/锁屏）/ PPK 规范 v2
- **OCL 表盘**：`.ocl`（gzip tar）可接管主页时钟页与锁屏页；安装到 `/sys_data/panel/ocl/<id>/<version>/`，
  `manifest.json` 支持 id/version/name/target(clock|lock|both)/overlay/entry；内容支持 **HTML/CSS/JS**
  （网页 iframe 560×170 预览，浏览器用 SVG foreignObject 烘焙为 RGB565 `face.rgb565` 上传）；
  也可直接带预烘焙 `face.rgb565`；`overlay=true` 时面板叠加实时时钟/日期/电量/天气/自定义，`false` 只显示底图
- OCL API：`GET /api/ocl`、`POST /api/ocl/upload?name=`、`POST /api/ocl/install?file=`、
  `POST /api/ocl/activate?target=&rel=`、`POST /api/ocl/deactivate?target=`、`POST /api/ocl/bake?target=&rel=`、
  `GET /api/ocl/file?id=&ver=&path=`；网页「设置 → OCL 表盘」上传/选择/预览/烘焙/激活/取消
- 规范文档：`docs/ocl-spec.md`；PPK 插件规范 v2：`docs/ppk-spec-v2.md`（manifest 全字段、生命周期、
  小组件协议、0.12 全部 HTTP API、权限与设计约定）
- 开机动画：见最终说明（后期可做面板启动后的开机画面；早期引导画面需改 boot/splash，未做）

### 0.11：0.10 修整
- 小组件页：清单里出现 native 字样的应用（B 站/计算器）整包跳过，不再启动其组件进程，修复打开组件页闪 B 站
- 应用页回到最初卡片式：合并后的功能+应用统一为 4×2 白色圆角卡片（24px 图标 + 16px 名称），每页 8 个，左右滑动/点页码翻页（翻页带动画）
- 笔端设置新增免输入开关：息屏（10s/关）、待机（开/关）、锁屏（开/关，uto_lock）
- 主页时钟颜色可设置：配置 clock_color（RRGGBB，默认 1D1B20），网页「设置 → 主页时钟颜色」取色器保存，笔端主页大数字直接使用该颜色
- 滑动动画：新增 nim_force，同一页面内翻页（应用页/组件页）也走 6 帧滑动过渡，不再生硬跳变

### 0.10 新增：功能页+应用页合一 MD3E 大卡片 / 主页无边界大数字 / 小组件双击 / 自动息屏
- **功能页与应用页合并**：view 1 与 view 11 渲染同一页 launcher，单页横向滑动（每项 150×146 大卡片）；
  卡片右上角名称、左下角 52×52 白色圆角容器图标（应用用 40×40 图标采样，功能/工具用矢量图标）；
  内容：查词/音乐/原厂/文件/设置/商店/游戏/重启/AI/番茄钟/网易云/阅读/课程表/手电筒/终端/管理 + 已安装应用；
  左右滑动找应用，上滑回时钟，下滑控制中心；卡片使用 MD3 tonal 底色
- **主页无边界设计**：去掉所有卡片/蒙版，直接在一整块预生成毛玻璃壁纸上放置内容；
  取消翻页时钟，恢复大号抗锯齿数字（左 70%），日期在下方；右栏上：电量/温度/天气（中文），右栏下：网页自定义
- **小组件**：双击卡片打开对应应用，下滑返回主页（单击提示“再点一次打开”）；保留上滑进入小组件页
- **自动息屏**：不在应用内且 10 秒无触摸/按键操作自动息屏（配置 `auto_off` 秒，0=关闭，网页设置可改）；
  亮屏仍是双击/电源键；进入应用期间不触发
- 设置页移除“翻页时钟/普通时钟”切换；网页设置移除时钟样式卡片，新增自动息屏秒数

### 0.9 新增：抗锯齿字体 / 应用页 MD3E 横向滑动 / 组件闪 B 站修复
- **字体全面抗锯齿（正常字形，不是点阵）**：全部默认字库换成 Noto Sans SC 灰度 alpha 位图，
  渲染时逐像素 alpha 混合：
  - 24px 界面字 137 个：8-bit alpha（`cnfont.h`）
  - 16px 汉字/标点 21409 个：4-bit alpha（`cjkfont.h`）
  - ASCII 可打印字符 95 个：10×16 4-bit alpha（`latin16.h`，混排文本里的数字/英文不再用 5×7 点阵）
  - 翻页时钟/普通时钟大数字：0-9 专用 80×100 4-bit alpha 数字字形（`digfont.h`），
    按目标高度采样混合，翻页时钟 94px、普通时钟 80px
  - 网页自定义字体上传改为同格式抗锯齿 PNF1（cn24 580B/字、cjk16 132B/字）
- **应用页按 MD3E 参考重做为一页横向滑动列表**：每项 100px（间距 6），56×56 圆角 18 图标容器
  + 40×40 应用图标（固定应用用 24px 图标）+ 16px 名称；不再分页，左右滑动找应用，
  底部有细滚动指示条；点击按滚动偏移命中
- **修复上滑小组件闪 B 站**：原因是 B 站 manifest 里有 `render:"native"` 的 `widgets/hot`
  组件，之前组件页会把所有组件（含 native）全部启动；现在只运行 `render:"declarative"` 的组件
  且只运行当前页的组件，翻页时才刷新新页（避免组件进程干扰画面）
- 桌面下拉/上滑：主页上滑进小组件、下滑控制中心保持不变

### 0.8 新增：主页双栏 / 预生成毛玻璃 / 小组件
- **主页（时钟页）重做**：左右两栏。左栏 70%（约 392px）为翻页时钟——两张 166×122 圆角数字卡、
  中缝/铰链、紫色冒号，日期在卡片下方；设置里仍可切普通大数字。右栏 30% 纵向两张卡：
  上卡显示「电量 xx% 充电 / 温度 xxC / 天气（中文，如 霾 +6C）」；下卡为网页「设置 → 主页右侧自定义内容」
  的文本（自动换行两行，`home_custom` 配置项）
- **预生成毛玻璃背景**：上传壁纸或首次启动时一次性生成模糊壁纸
  `wallpaper_blur.rgb565`（16px 块均值 + 双线性放大 + 提亮），运行时只做整屏贴图，不做实时模糊；
  所有卡片半透明叠在模糊壁纸上（MD3 frosted）
- **控制中心磁贴加图标**：WiFi / 电筒 / 截图 / 锁定 / 待机 5 个 96×54 圆角快捷开关，
  图标 + 文字，选中态 primaryContainer 紫
- **应用列表改版**：应用页改成应用抽屉风格——44×44 圆角 tonal 图标容器（已安装 App 用 32×32 图标采样，
  固定应用用 24px 图标）+ 16px 名称，4×2 排列，无白卡片底，直接浮在模糊壁纸上
- **桌面上滑小组件（兼容 Xiangsu PenOS 组件协议）**：主页上滑打开小组件页（2×2，每页 4 个）。
  扫描已安装应用 manifest 的 `widgets`，以环境变量 `PAPP_WIDGET_OUT`（JSON 输出文件）+ `PAPP_WIDGET_ID`
  执行 `widgets/<entry>`，1.5 秒超时；渲染 schema 1 的 `text` 布局（title/body/subtitle）和
  `metric` 布局（title/value/unit/subtitle/progress{current,total}/footer/accent）。点卡片打开对应 App；
  已实测 wordcard「今日复习」和 timetable「课程表」组件，旧版 calc 组件输出非 JSON 显示“暂不可用”
- 字体：16px 字库补充 U+00B7 及 U+2000-206F、U+FF00-FFEF 区间（共 21409 字），修复「·」和全角标点显示

### 0.7 新增：笔端应用管理 / Material Design 3 / 字体 / 翻页时钟
- **笔端应用管理**：应用页新增「管理」磁贴（view 27）：已安装应用 / 安装包两个页签，
  3 行一页；已安装应用可「打开」「卸载」（点两次确认），安装包列表直接「安装」
- **Material Design 3**：面板整体切换 MD3 配色（primary #6750A4 / surface #FEF7FF /
  primaryContainer #EADDFF 等），卡片 16px 圆角、按钮/磁贴改胶囊/圆角样式、应用磁贴 tonal 容器色；
  控制中心改 MD3 快捷开关（圆角方块 + 胶囊滑条）；网页整站用 MD3 sober 风格重构（浅色 surface、
  tonal 按钮、圆角卡片、胶囊导航）
- **字体**：默认字库换成 Noto Sans SC（24px 界面字 149 个 + 16px 汉字/标点约 2.1 万，重新生成
  `cnfont.h` / `cjkfont.h`）；网页「设置 → 字体」可上传 .ttf/.otf/.woff/.woff2，浏览器用 FontFace +
  Canvas 把字库栅格化成 PNF1 位图字体（`/sys_data/panel/fonts/cn24.pnf`、`cjk16.pnf`）上传，面板
  运行时切换；支持「恢复默认 Noto」（`POST /api/font?kind=cn24|cjk16`、`POST /api/font/delete`）
- **翻页时钟**：设置页头部按钮或网页「设置 → 主页时钟样式」切换普通/翻页时钟；
  翻页样式为两张 124×78 圆角数字卡 + 中缝/铰链 + 双点冒号，日期/天气在下方
- **相机**：未完成（见已知限制）

### 0.6 补充：网页应用管理器
- 网页新增 **「应用」** 页签：列出已安装应用（名称、id、版本、占用大小、是否运行中），
  支持 **打开**（在笔端直接启动）和 **卸载**（删除 `/sys_data/panel/apps/<id>` 整个目录，含 data）
- 同页列出 `media/packages` 里的安装包（.ppk/.papp）可直接点 **安装**，也支持选择文件
  **上传并安装**；安装完成自动刷新应用列表
- 新增 API：`GET /api/apps`、`POST /api/app/launch?id=`、`POST /api/app/uninstall?id=`

### 0.6 新增：终端 / .ppk 安装包 / SDK
- **笔端终端**：应用页新增“终端”磁贴（云朵下一页），支持输入 Linux 命令（复用笔屏键盘，点“输入”输入、
  “运行”执行、“清空”清屏；输出显示最近 5 行；命令 15 秒超时自动杀掉）
- **网页终端**：网页新增“终端”页签，命令以 root 运行、单条最多 8 秒，带快速命令按钮
- **.ppk 安装包**：gzip tar 归档，含 `manifest.json` + `payload/` + 可选 `install.sh`/`uninstall.sh`，
  安装到 `/sys_data/panel/ppk/<id>/<version>/`；网页“系统 → 安装扩展包”上传 `.ppk`/`.papp` 直接安装
- **.papp 兼容**：同一安装器识别 `.papp`（Xiangsu 应用包）并安装到 `apps/<id>/<version>/`，装完自动刷新应用页
- **系统级 SDK**：`sdk/penos_sdk.h`（日志、通知、本地 HTTP API、状态读写）+ 示例 `sdk/example/`
  + 打包脚本 `sdk/pack.ps1`；形成 `.ppk` 安装包
- **规范文档**：`docs/ppk-spec.md`（格式、manifest 字段、安装路径/环境变量、状态文件、API、SDK 用法）

### 0.5 新增：图片查看器 / iOS 控制中心 / 方向动画
- **图片查看器**：文件管理器“图片”分类点任意图片即可全屏查看（JPG/PNG/BMP；
  竖图自动旋转 90° 铺满，横图等比缩放居中）；黑色底，左上“返回”，右下页码；
  左右滑动或点屏幕左右两侧切换上一张/下一张；“返回”回到图片列表
  - 由 `imgdec` 辅助程序解码：JPEG 用设备自带 libturbojpeg，PNG 用 libz + 自写解析，
    BMP 直读（24/32 位）；结果缩放到 560×170 以内转 RGB565 交给面板显示
- **iOS 风格控制中心**：半透明暗色磨砂底、5 个圆形开关（WiFi/电筒/截图/锁定/待机，
  开启时变蓝/黄/绿）、亮度/音量横向胶囊滑条（点击设值）、底部状态行（电量+充电+温度+WiFi IP）和“收起”
- **方向动画**：所有页面切换按手势方向滑入——下滑从上方渐入、上滑从下方渐入、
  左滑从右侧进入、右滑从左侧进入；控制中心打开/收起同样上下滑动

### 0.4 新增：控制中心 / 双击亮屏 / 省电 / 长续航待机
- **桌面下拉控制中心**：在时钟页或应用页向下滑动打开（时钟页左滑/点底部圆点进入应用页）；
  控制中心显示 WiFi 状态（IP）、电量%、充电状态、温度；按钮：手电筒、WiFi（跳到 WiFi 页）、
  截图、锁定、亮度 ±、音量 ±、待机开/关、收起；上滑或点“收起”返回桌面
- **息屏双击亮屏**：息屏时 600ms 内连续触摸两次才亮屏（单次不亮）；电源键仍可单次点亮；
  亮屏的那次触摸不会误触界面
- **降低功耗**：息屏时主循环轮询间隔 100ms→300ms、停止渲染、暂停温度/天气刷新与 30 分钟天气请求；
  仍需响应的闹钟/番茄钟/自动锁屏不受影响
- **长续航待机模式**：控制中心“待机 开/关”或网页“设置 → 长续航待机”切换；开启后息屏时
  自动关闭 FTP 服务器、暂停温度/电量/天气刷新并降低刷新频率，亮屏后恢复（FTP 需手动重开）；
  开启待机时和待机状态下息屏时，如果原厂系统（guliteos_test）还在后台运行，会直接关掉它
  （如果正在原厂页则回到桌面；之后从“原厂”入口仍可重新打开）
- **电量**：读 GPADC 通道 0 + `charge_detect`（硬件没有标准 power_supply，按 2275..3185 线性估算 0-100%，
  仅供参考）；`/api/status` 增加 `battery`、`charging`、`standby` 字段

### 0.4 补充：过渡动画方向 / 双键截图 / 3 个新游戏
- **动画方向**：桌面下滑打开控制中心时页面从上方渐入，收起时向上滑出；
  桌面左滑进应用页、其他页面切换保持从右向左滑入
- **双键截图**：同时按住电源键 + 返回键（先按哪个都行）即截图到图片目录，松手不会息屏/返回
- **新游戏**（应用 → 游戏）：`猜大小`（两颗骰子）、`石头剪刀布`、`打地鼠`，游戏菜单改为 2×3
- 24px 字库补充：猜 大 小 石 头 剪 刀 布 打 地 鼠（现 136 字）

### 笔屏 PIN 锁
- 网页“设置 → 笔屏 PIN”设 4 位数字；笔端“设置 → 锁定”或网页“锁定笔屏”立即锁屏
- 锁屏界面只显示壁纸和大号时间；**下滑**弹出数字键盘输入 4 位 PIN 自动解锁，
  PIN 错误提示并清空；键盘界面**上滑**可回到时间+壁纸
- **息屏后 10 秒内未唤醒 → 自动锁定**（需已设置 PIN；10 秒内按电源键/touch 唤醒则不锁）
- 锁定期间触摸、返回键、笔头都无效；电源键仍可息屏/唤醒

### 温度 / 手电筒 / FTP
- **温度**：每 5 秒读 `thermal_zone0..2` 取最高值；设置页右上角显示 `41C`，
  `/api/status` 带 `temp`，网页设置状态行显示温度
- **手电筒**：应用页“手电筒”磁贴（灯光图标）或网页“系统 → 手电筒”开关，
  控制 `white_led` / `white_led_2`；Xiangsu App 启动/退出后会恢复手电筒状态
- **FTP 服务器**：网页“系统 → FTP 服务器”开关（匿名，可上传/下载），地址
  `ftp://<笔IP>:2121`，根目录 `/sys_data/panel/media`（music/images/books）；
  用系统自带 `tcpsvd -vE 0.0.0.0 2121 ftpd -wA`，日志 `/sys_data/panel/logs/ftp.log`

### 日历月视图 / 天气 / 截图 / 网易云多榜单
- **月历**：课程表页右上角切换“月历/列表”，月历显示 7 列日期、今天高亮、有课的日子有圆点；
  点 `<` `>` 或上下滑动切换月份
- **天气**：`wttr.in` 免 Key 天气，时钟页日期下方显示“城市 温度 天气”（如 Zaozhuang +6C Smoky haze）；
  网页“设置”有天气卡片和“刷新天气”；后台每 30 分钟刷新一次
- **截图**：笔端“设置 → 截图”或网页“系统 → 保存截图到笔”，存为
  `/sys_data/panel/media/images/shot_YYYYMMDD_HHMMSS.bmp`，可在文件管理器“图片”或网页查看/下载
- **网易云多榜单**：笔端网易云页头切换 热歌榜 / 新歌榜 / 飙升榜；网页网易云搜索框下显示最近 8 条搜索历史（本机浏览器保存），点击即可重搜

### 笔端文件管理
- 首页“文件”不再只是网页地址页，改成文件管理器：
  - 音乐 / 图片 / 书籍三个分类标签
  - 列表显示文件名、大小，每页 3 个，可点页标或上下滑动翻页
  - 音乐：点击播放/停止；书籍：点击直接在阅读器打开（读完返回文件页）；图片：提示到网页预览
  - 每行右侧“删除”按钮（红色），删除时若正在播放则先停止
  - 文件列表与网页上传共用 `/sys_data/panel/media/{music,images,books}`

### 页面过渡
- 切换页面时约 100ms 的左滑过渡（新页从右侧滑入，旧页左移），不再白闪；
  原厂页、后台 App、上下同页翻页不播放过渡

### 应用页美化
- 图标后加彩色圆形底托（6 种浅色轮换），固定的 游戏/重启/AI/番茄钟/网易云/阅读/课程表
  与已安装 App 统一风格；标题栏显示“共 N 个”，底部页码圆点；已安装 App 仍自动扫描

### 笔端网易云
- 入口：**应用 → 网易云**（应用页固定磁贴，云图标）
- 进入后自动拉取热歌榜（`/api/playlist/detail?id=3778678`），最多 24 首、每页 3 首，
  可上下滑动或点 `1/2` 翻页，右上角刷新
- 点歌曲 → `ne_play.sh`：取播放地址 → VIP/版权歌曲直接提示“VIP歌曲无法播放” →
  免费曲目把 `http://` 换成 `https://` 下载到 `/sys_data/panel/media/music/NE_<id>_<歌名>.mp3`
  → 自动调用现有播放器开始播放
- 播放在后台继续（回到桌面也不停），音乐页可看到播放中状态并可停止
- 网页“网易云”页有“在笔端打开网易云”按钮，可直接跳到笔端页面
- 实测热歌榜抽样 6 首中 5 首可免登录播放

### 原厂系统入口（取代之前的相机/独立 OCR 方案）
- “原厂”图标进入原厂 `guliteos_test` 界面：**扫描查词、语音搜索、语法分析、听写**
- 原厂 App 开机后在后台运行，原厂相机/ISP0 正常初始化
- `libhidefb.so` 把原厂 framebuffer 重定向到 `/tmp/stockfb`，我们的面板显示它
- 原厂 App 常驻后台：离开原厂页不杀，再进入不用重新等“作业帮”启动
- 切到原厂页才把触摸/侧键和输入放行给原厂，离开后立即抓回
- 左键从原厂页退出回 PenOS；笔头在 PenOS 里打开原厂扫描
- 查词图标仍直接打开 Xiangsu 词典 App（`dict`）

### 待机
- 短按右键（`event0/116`）熄屏/唤醒；长按 2 秒关机；触摸也可唤醒
- 不自动息屏；只在按电源键时进入息屏

### 笔端 DeepSeek
- 应用 → **AI**：笔上输入问题、显示回答；API Key 和模型在**网页设置**里保存到笔
- 笔端自己通过 `/sys_data/panel/ai_helper` 调 `api.deepseek.com/chat/completions`
  - `ai_helper` 动态链接原机 `libssl.so.1.1`/`libcrypto.so.1.1`，支持 HTTPS POST，不校验 CA
  - 回答 JSON 在面板内解析并显示（16×16 中文字库，自动换行）
- 网页 AI 页的 **“发送到笔端”** 会把手机里输入的中文问题直接发到笔端 AI 并显示结果
- 笔端屏幕键盘目前仍是**英文**；中文请先用网页“发送到笔端”。

### App 包
随包带上用户提供的三个 `.papp`，位于 `apps/`：

- `pen-calc-1.0.2.papp`
- `pen-wordcard-1.0.2.papp`
- `pen-asia.xiangsu.bili-1.3.1.papp`

安装时 `install-device.sh` 会调用原厂 `panel.xiangsu app install` 安装它们
（已安装则跳过）。安装日志在 `/sys_data/panel/logs/install-apps.log`。

### 音乐、WiFi、游戏
- 音乐：曲目列表、上一首/播放停止/下一首/关闭，中文 UI；MP3/WAV
- WiFi：笔端小键盘输入 SSID/密码；直接控制 `wpa_supplicant`，保留旧网络并备份；
  入口在 **设置 → WiFi**（首页不再放 WiFi 图标），网页设置页也有 WiFi 卡片
- 游戏：2048、贪吃蛇、井字棋

### 手机网页（Material Design 3 / sober）
- 0.7 起整站重做为 MD3 sober 风格：surface 浅色背景、primary 紫色 tonal 按钮、
  16-20px 圆角卡片、胶囊导航标签、无渐变毛玻璃；界面更克制、信息层级更清楚
- 文件、音乐、图片上传/下载/删除/播放
- 商店：安装/更新/刷新，轮询安装状态
- 网易云：搜索歌名/歌手，把免费曲目（含翻唱/纯音乐）下载到笔端音乐库，
  然后在笔端“音乐”页播放；VIP/版权歌曲会直接提示“免登录无法播放”
- 番茄钟：开始/暂停/重置/切换阶段，显示进度与已完成数量
- 设置：WiFi 状态与“在笔端打开 WiFi”、亮度、音量、壁纸、DeepSeek Key/模型
- AI：浏览器直接调用 DeepSeek；“发送到笔端”让笔端提问
- 系统：打开/退出词典 App、关闭前台应用、重启 PenOS、彻底恢复原厂

## 已知限制 / 后续

- 笔端屏幕键盘只有英文；拼音候选键盘未做。当前中文入口是网页“发送到笔端”
- 网易云音乐（网页“网易云”页 + 笔端“应用 → 网易云”）为**免登录**方式：
  - 搜索：`GET https://music.163.com/api/search/get?s=<关键词>&type=1&limit=15`
  - 取地址：`GET https://music.163.com/api/song/enhance/player/url?id=<id>&ids=%5B<id>%5D&br=128000`
  - 免费曲目/翻唱会返回 `http://...mp3`，改成 `https://` 后下载到 `/sys_data/panel/media/music/`
  - 周杰伦原版《晴天》等 VIP/版权曲目返回 `"url":null`，**免登录无法播放**，需要登录/会员才能听原版
- **相机（0.7 未完成）**：厂商 `video_capture` 的 NV12 帧没有 AE/AWB（过曝/偏色），
  `video_preview` 走 DRM overlay 无法从 fb 读取；自写 V4L2（/dev/video3、4，mplane NV12）
  在停掉原厂 App 后可 REQBUFS/STREAMON 但拿不到帧。需要继续逆向原厂 ISP/相机通路
  （ocrd / libcamhook 等）后才能做真正的拍照；OCR 同样只在原厂 App / Xiangsu 词典 App 内，没有命令行接口
- 商店目录来自 Xiangsu 官方接口，商品数量取决于服务端
- API Key 明文保存在 `/sys_data/panel/config/settings`，网页无登录认证；只在可信 WiFi 使用
- 没有 `hostapd`/`dnsmasq`，无法做无 WiFi 的 AP 配网
- 原厂二进制/系统资源不在包内：`/mnt/userapp/guliteos_test`、`/sys_data/panel/panel.xiangsu`、
  `/mnt/resource/...` 等仍依赖机器本身；本包只负责 PenOS 侧文件和 `.papp`
- 部分 Xiangsu App 会自己 `EVIOCGRAB` 触摸；此时面板收不到触摸，长按强制退出不可用，
  用网页“关闭前台应用”兜底

## 目录

```
penos-lite/
  README.md
  apps/                     三个随包 .papp
  build/
    panel                   预编译 arm 静态面板
    libhidefb.so            glibc 2.25 ARM 预加载：隐藏原厂 fb
    ai_helper               glibc 2.25 ARM HTTPS POST helper
    store_get               glibc 2.25 ARM HTTPS GET helper（商店）
  src/
    panel.c                 单文件 C 面板（HTTP/UI/音乐/WiFi/游戏/AI/商店/番茄钟/原厂入口）
    cnfont.h                24×24 界面字库
    cjkfont.h               16×16 汉字 + 中文标点字库
    font5x7.h, minimp3.h
  web/index.html            手机网页（Material Design 3 / sober）
  scripts/
    pre_run.sh, boot.sh, S65usb-gadget
    install-device.sh       设备端安装（含 .papp 安装）
    store_install.sh        商店 .papp 下载/校验/解包/安装
    ne_play.sh              笔端网易云：取播放地址并下载到音乐库
    build.ps1 / build.cmd
    install.ps1 / install.cmd
    package.ps1             打完整发布 zip
tools/
  hidefb.c                  libhidefb 源码
  ai_helper.c               AI helper 源码
  store_get.c               商店 HTTPS GET 源码
  ssl/                      从笔上拉取的 libssl/libcrypto（重编用）
  gen-cnfont.py, gen-cjkfont.py
```

## 构建

需要 Zig（Windows 版即可），放在：

```
tools\zig\zig-x86_64-windows-0.17.1\zig.exe
```

```powershell
cd penos-lite
powershell -NoProfile -ExecutionPolicy Bypass -File .\scripts\build.ps1
```

产物：

- `build/panel`（arm-linux-musleabi 静态，约 2.7MB）
- `build/libhidefb.so`（arm-linux-gnueabihf，glibc 2.25）
- `build/ai_helper`（arm-linux-gnueabihf，glibc 2.25，链接 `tools/ssl`）
- `build/store_get`（arm-linux-gnueabihf，glibc 2.25，链接 `tools/ssl`）

字库（需要 Windows 微软雅黑）：

```powershell
python tools\gen-cnfont.py
python tools\gen-cjkfont.py
```

打完整包（包含 `apps/`、`tools` 构建源）：

```powershell
powershell -NoProfile -ExecutionPolicy Bypass -File .\scripts\package.ps1
```

## 安装 / 恢复

```powershell
cd penos-lite
.\scripts\install.cmd
```

脚本会检查 LomboTech-N7，暂存到 `/tmp/penos-lite/`，运行 `install-device.sh`，
原子替换面板/网页/helper/预加载库/`pre_run.sh`，然后用原厂 `panel.xiangsu app install`
安装 `apps/*.papp`（已安装的同版本跳过），最后重启。

只安装不重启：

```powershell
.\scripts\install.cmd -NoReboot
```

彻底恢复原厂：

```powershell
.\scripts\install.cmd -Restore
```

原版备份保留在：

- `/sys_data/panel/panel.xiangsu`
- `/sys_data/panel/pre_run.sh.before`

## 实现要点

- `/etc/init.d/S60lombo-pen` 执行 `/data/pre_run.sh`，返回非 0 跳过原厂完整启动。
- panel 打开看门狗；原厂 `guliteos_test` 在后台运行时打不开看门狗是正常的。
- 原厂 App 的 framebuffer 经 `libhidefb.so` 改到 `/tmp/stockfb`；原厂页只读它显示。
- 触摸/侧键用 `EVIOCGRAB` 在 PenOS、Xiangsu App、原厂之间切换；电源键始终由 panel 独占。
- 启动 Xiangsu App 时面板只解除触摸和侧键 grab，`/tmp/stock_input_enabled` 仍为 0，
  隐藏的原厂 App 继续被 `libhidefb.so` 拦截；App 退出后重新 grab。
- 商店安装器直接解包 `.papp`；Android/Xiangsu 应用目录结构为
  `apps/<id>/<version>/{app,icon.rgb,widgets}` + `apps/<id>/{current,manifest.json}`。
- 应用页每次进入时扫描安装目录；商店安装完成和 App 退出时也会重新扫描。
- AI helper 以 `LD_PRELOAD`/动态链接方式使用原机 OpenSSL 1.1，不把 CA 校验当阻断；
  返回体由 panel 解析 `choices[0].message.content`。
- 网页 AI 页“发送到笔端”调用 `POST /api/ai/ask`，面板把文本填入 AI 页并开始请求。

## 注意

- 网页无身份认证，只在可信 WiFi 使用。
- API Key、模型保存在 `/sys_data/panel/config/settings`，会随 ADB/网页设置可读。
- 原厂 App、系统资源、Xiangsu 面板等不重新分发；本包仅含 PenOS 侧文件、工具源码和
  用户提供的 `.papp`。
- 当前 0.3 的已知未完成项见“已知限制 / 后续”。
