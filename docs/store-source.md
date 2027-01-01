# 双源应用商店（xs源 + GitHub源）

PenOS Lite 应用商店同时显示两个软件源：

| 源（显示标签） | 目录地址 | 说明 |
| --- | --- | --- |
| **xs源**（原翔速） | `https://xiangsudev.cn/plugin-center/api/pen_apps.json` | 原有 Xiangsu 插件中心 |
| **GitHub源** | `https://raw.githubusercontent.com/systemerror111/penoslite/store/xs.json` | 本仓库 `store` 分支 |

笔端通过镜像拉取 xs源，按顺序回退：

1. `https://ghproxy.net/https://raw.githubusercontent.com/systemerror111/penoslite/store/xs.json`
2. `https://gh-proxy.com/https://raw.githubusercontent.com/systemerror111/penoslite/store/xs.json`
3. `https://raw.githubusercontent.com/systemerror111/penoslite/store/xs.json`

每个目录请求超时 20 秒（`store_get URL OUT [超时秒]`），失败自动换下一个镜像；
安装包下载默认 90 秒超时。`xs.json`、`catalog.json`、`index.json` 三个文件内容相同，笔端实际请求 `xs.json`
（换文件名是为了绕过 raw / ghproxy 的旧缓存）。

## 笔端表现

- 应用页第 1/4 页「商店」或网页「商店」标签：两个源的目录并行拉取、合并显示；
- 每行来源标签：`xs源`（淡紫）/ `GitHub`（淡蓝）；
- 状态栏：`共 N 个 xs源a GitHubb`；
- 安装流程不变：`store_install.sh <id> <version> <downloadUrl> <sha256>` 下载 → 校验 SHA-256 →
  解包 → 校验 manifest id/version → 安装到 `/sys_data/panel/apps/<id>/<version>/`；
- 目录缓存：`/tmp/pen_store.json`（翔速）、`/tmp/pen_store_gh.json`（xs源），重启后首次进商店拉取；
- 网页 `/api/store` 返回每个 app 的 `"source":"xiangsu"|"github"` 与顶层 `"sources":{"xiangsu":a,"github":b}`。

## xs源当前应用（10 个，版本 1.0.0）

| 应用 | id | 说明 |
| --- | --- | --- |
| 秒表 | stopwatch | 毫秒计时、暂停、单圈、重置 |
| 倒计时 | timer | 1/3/5/10/25 分钟倒计时，到点响铃 |
| 单位换算 | unitconvert | 厘米⇄英寸、千克⇄磅、摄氏度⇄华氏度 |
| 系统信息 | sysinfo | 电量、温度、运行时间、内存、存储、网络 |
| 日历 | calendar | 月历、今天高亮、翻月 |
| 世界时钟 | worldclock | 北京/东京/伦敦/纽约时间 |
| 节拍器 | metronome | 40-240 BPM、四拍指示灯、滴答声 |
| 习惯打卡 | habits | 喝水/阅读/运动/早起，每日计数按天保存 |
| 进制转换 | baseconv | 十进制 / 十六进制 / 二进制互转 |
| 画板 | sketch | 触屏涂鸦、5 种颜色、清空 |

## 发布 / 更新应用

1. 在 `main` 分支 `papps/build.ps1` 生成 `papps/dist/<id>-<version>.papp`；
2. 切到 `store` 分支（orphan 分支，只有目录和 `.papp`）：
   - 把 `.papp` 放进 `papps/`；
   - 更新 `xs.json`（同步 `catalog.json`、`index.json`）的 `apps[]`：
     `id`、`name`、`summary`、`category`、`latestVersion`、`minPanelVersion`、
     `downloadUrl`（`https://ghproxy.net/https://raw.githubusercontent.com/systemerror111/penoslite/store/papps/<file>`）、
     `sha256`、`size`；
3. 提交并推送 `store` 分支；
4. 笔端商店点「刷新」或重启后首次打开商店即可看到。

## 相关代码

- 面板 `src/panel.c`：`STORE_GH_URLS`、`store_fetch_start_src`、`store_fetch_done_src`、`store_parse_file_src`、
  `store_rebuild`、`store_draw_src_badge`、`draw_store_page`、`api_store`；
- 下载器 `tools/store_get.c`（https、可选超时参数、校验 HTTP 200）；
- 源码分支内容生成脚本 `tools/make_store_branch.py`；
- Web `web/index.html` 商店标签显示来源标签与两源数量。

## 网页应用顺序

网页「应用 → 应用顺序（笔端应用页）」可用 ↑ ↓ 调整已安装应用在笔端应用页的先后顺序，点「保存顺序」立即生效：

- 存储：`/sys_data/panel/config/app_order`（每行一个应用 id，最新在前）；
- 笔端：`app_list_scan()` 读取该文件重排 `app_list`，应用页按此顺序显示；未列出的应用按 id 排后；
- 接口：`GET /api/app_order` → `{"apps":[{"id","name"}...]}`（当前顺序，不含 dict），
  `POST /api/app_order`（body `order=id1,id2,...`）保存并重排。
