# GitHub 软件源（`store` 分支）

PenOS Lite 应用商店现在同时显示两个软件源：

| 源 | 目录地址 | 说明 |
| --- | --- | --- |
| 翔速源 | `https://xiangsudev.cn/plugin-center/api/pen_apps.json` | 原有 Xiangsu 插件中心 |
| PenOS GitHub 源 | `https://raw.githubusercontent.com/systemerror111/penoslite/store/catalog.json` | 本仓库 `store` 分支 |

笔端通过镜像拉取 GitHub 源，按顺序回退：

1. `https://ghproxy.net/https://raw.githubusercontent.com/systemerror111/penoslite/store/catalog.json`
2. `https://gh-proxy.com/https://raw.githubusercontent.com/systemerror111/penoslite/store/catalog.json`
3. `https://raw.githubusercontent.com/systemerror111/penoslite/store/catalog.json`

每个目录请求超时 20 秒（`store_get URL OUT [超时秒]`），失败自动换下一个镜像；
安装包下载默认 90 秒超时。`catalog.json` 与 `index.json` 内容相同（`index.json` 保留兼容）。

## 笔端表现

- 应用页第 1/4 页「商店」或网页「商店」标签：两个源的目录并行拉取、合并显示；
- 每行有来源小标签：`翔速`（淡紫）/ `GitHub`（淡蓝）；
- 状态栏显示：`共 N 个 翔速a GitHubb`；
- 安装流程不变：`store_install.sh <id> <version> <downloadUrl> <sha256>` 下载 → 校验 SHA-256 →
  解包 → 校验 manifest id/version → 安装到 `/sys_data/panel/apps/<id>/<version>/`；
- 安装完成/失败状态显示在商店页顶部和网页商店标签；
- 目录缓存：`/tmp/pen_store.json`（翔速）、`/tmp/pen_store_gh.json`（GitHub），重启后首次进商店拉取；
  网页 `/api/store` 返回每个 app 的 `"source":"xiangsu"|"github"` 与顶层 `"sources":{"xiangsu":a,"github":b}`。

## 当前 GitHub 源应用（1.0.0）

| 应用 | id | 版本 | 包 |
| --- | --- | --- | --- |
| 秒表 | stopwatch | 1.0.0 | `papps/stopwatch-1.0.0.papp` |
| 倒计时 | timer | 1.0.0 | `papps/timer-1.0.0.papp` |
| 单位换算 | unitconvert | 1.0.0 | `papps/unitconvert-1.0.0.papp` |
| 系统信息 | sysinfo | 1.0.0 | `papps/sysinfo-1.0.0.papp` |
| 日历 | calendar | 1.0.0 | `papps/calendar-1.0.0.papp` |

## 发布 / 更新应用

1. 在 `main` 分支用 `papps/build.ps1` 生成 `papps/dist/<id>-<version>.papp`；
2. 切到 `store` 分支（orphan 分支，只有目录和 `.papp`）：
   - 把 `.papp` 放进 `papps/`；
   - 更新 `catalog.json`（同时同步 `index.json`）的 `apps[]`：
     `id`、`name`、`summary`、`category`、`latestVersion`、`minPanelVersion`、
     `downloadUrl`（`https://ghproxy.net/https://raw.githubusercontent.com/systemerror111/penoslite/store/papps/<file>`）、
     `sha256`、`size`；
3. 提交并推送 `store` 分支；
4. 笔端商店点「刷新」或重启后首次打开商店即可看到。

提示：`raw.githubusercontent.com` / `ghproxy.net` 有缓存，更新目录若未立刻生效，可换一个目录文件名
（同步改面板 `STORE_GH_URLS`）或等待缓存过期；包文件名带版本号一般不会有缓存问题。

## 相关代码

- 面板：`src/panel.c` 的 `store_*`（`STORE_SRC_XS/STORE_SRC_GH`、`STORE_GH_URLS`、`store_fetch_start_src`、
  `store_fetch_done_src`、`store_parse_file_src`、`store_rebuild`、`draw_store_page`、`api_store`）；
- 下载器：`tools/store_get.c`（https，可选超时参数，校验 HTTP 200）；
- Web：`web/index.html` 商店标签显示来源标签与两源数量；
- 源分支内容生成脚本：`tools/make_store_branch.py`。
