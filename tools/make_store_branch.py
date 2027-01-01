# -*- coding: utf-8 -*-
"""Build GitHub store branch content: index.json + papps/*.papp + README.md"""
import os, glob, json, hashlib, shutil, io
base = r"C:\Users\zhuzhu\Desktop\platform-tools"
dist = os.path.join(base, "penos-lite", "papps", "dist")
out = os.path.join(base, "tools", "storebranch")
if os.path.exists(out):
    shutil.rmtree(out)
os.makedirs(os.path.join(out, "papps"), exist_ok=True)
BASE_URL = "https://ghproxy.net/https://raw.githubusercontent.com/systemerror111/penoslite/store/"

manifests = {}
for app in ["stopwatch", "timer", "unitconvert", "sysinfo", "calendar"]:
    m = json.load(io.open(os.path.join(base, "penos-lite", "papps", app, "manifest.json"), encoding="utf-8"))
    manifests[app] = m

apps = []
for fp in sorted(glob.glob(os.path.join(dist, "*.papp"))):
    fn = os.path.basename(fp)
    app = fn.split("-")[0]
    m = manifests.get(app, {})
    data = open(fp, "rb").read()
    apps.append({
        "id": m.get("id", app),
        "name": m.get("name", app),
        "summary": m.get("summary", ""),
        "category": m.get("category", "工具"),
        "latestVersion": m.get("version", "1.0.0"),
        "minPanelVersion": m.get("minPanelVersion", "0.14.0"),
        "downloadUrl": BASE_URL + "papps/" + fn,
        "sha256": hashlib.sha256(data).hexdigest(),
        "size": len(data),
    })
    shutil.copyfile(fp, os.path.join(out, "papps", fn))

idx = {
    "schema": 2,
    "source": "PenOS GitHub 源",
    "baseUrl": BASE_URL,
    "updated": "2027-01-01",
    "apps": apps,
}
io.open(os.path.join(out, "index.json"), "w", encoding="utf-8", newline="\n").write(
    json.dumps(idx, ensure_ascii=False, indent=2) + "\n")
io.open(os.path.join(out, "catalog.json"), "w", encoding="utf-8", newline="\n").write(
    json.dumps(idx, ensure_ascii=False, indent=2) + "\n")
readme = """# PenOS Lite GitHub 软件源（`store` 分支）

PenOS Lite 应用商店的第二个软件源。笔端面板会同时显示：

- **翔速源**：`https://xiangsudev.cn/plugin-center/api/pen_apps.json`
- **GitHub 源**：`https://raw.githubusercontent.com/systemerror111/penoslite/store/catalog.json`（`index.json` 为同一内容的别名）（笔端通过 `ghproxy.net` 镜像拉取，回退 gh-proxy.com / raw）

## 当前应用

| 应用 | id | 版本 | 说明 |
| --- | --- | --- | --- |
| 秒表 | stopwatch | 1.0.0 | 毫秒计时、暂停、单圈、重置 |
| 倒计时 | timer | 1.0.0 | 1/3/5/10/25 分钟倒计时，到点响铃 |
| 单位换算 | unitconvert | 1.0.0 | 长度/重量/温度换算 |
| 系统信息 | sysinfo | 1.0.0 | 电量、温度、运行时间、内存、存储、网络 |
| 日历 | calendar | 1.0.0 | 月历、今天高亮、翻月 |

## index.json 字段

与翔速目录兼容：`apps[].id`、`name`、`summary`、`category`、`latestVersion`、
`minPanelVersion`、`downloadUrl`（https 绝对地址）、`sha256`、`size`。
安装包位于本分支 `papps/<id>-<version>.papp`，由笔端 `store_install.sh` 下载、校验 SHA-256 后安装到
`/sys_data/panel/apps/<id>/<version>/`。

## 发布新应用

1. 把 `.papp` 放到 `papps/<id>-<version>.papp`；
2. 在 `catalog.json`（及 `index.json`）的 `apps` 数组加入条目（`downloadUrl` 用本分支 raw 地址，`sha256`/`size` 填写正确值）；
3. 提交到 `store` 分支即可，笔端商店刷新后可见。

本分支只存放软件源目录和 `.papp` 安装包；面板/源码在 `main` 分支。
"""
io.open(os.path.join(out, "README.md"), "w", encoding="utf-8", newline="\n").write(readme)
print("storebranch built", len(apps), "apps")
print(json.dumps(idx, ensure_ascii=False, indent=1)[:400])
