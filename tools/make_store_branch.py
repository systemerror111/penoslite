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
for app in ["stopwatch", "timer", "unitconvert", "sysinfo", "calendar", "worldclock", "metronome", "habits", "baseconv", "sketch"]:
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
    "source": "xs源",
    "baseUrl": BASE_URL,
    "updated": "2027-01-01",
    "apps": apps,
}
io.open(os.path.join(out, "index.json"), "w", encoding="utf-8", newline="\n").write(
    json.dumps(idx, ensure_ascii=False, indent=2) + "\n")
io.open(os.path.join(out, "catalog.json"), "w", encoding="utf-8", newline="\n").write(
    json.dumps(idx, ensure_ascii=False, indent=2) + "\n")
io.open(os.path.join(out, "xs.json"), "w", encoding="utf-8", newline="\n").write(
    json.dumps(idx, ensure_ascii=False, indent=2) + "\n")
readme = """# xs源（PenOS Lite 应用商店 GitHub 分支）

PenOS Lite 应用商店的第二个软件源，显示标签为 **xs源**（对应笔端 `store` 分支）。笔端同时显示：

- **翔速源**：`https://xiangsudev.cn/plugin-center/api/pen_apps.json`
- **xs源**：`https://raw.githubusercontent.com/systemerror111/penoslite/store/xs.json`
  （笔端经 `ghproxy.net` 镜像拉取，失败自动回退 `gh-proxy.com` / raw）

`xs.json`、`catalog.json`、`index.json` 内容相同，笔端实际请求 `xs.json`。

## 当前应用（10 个）

| 应用 | id | 版本 | 说明 |
| --- | --- | --- | --- |
| 秒表 | stopwatch | 1.0.0 | 毫秒计时、暂停、单圈、重置 |
| 倒计时 | timer | 1.0.0 | 1/3/5/10/25 分钟倒计时，到点响铃 |
| 单位换算 | unitconvert | 1.0.0 | 长度/重量/温度换算 |
| 系统信息 | sysinfo | 1.0.0 | 电量、温度、运行时间、内存、存储、网络 |
| 日历 | calendar | 1.0.0 | 月历、今天高亮、翻月 |
| 世界时钟 | worldclock | 1.0.0 | 北京/东京/伦敦/纽约时间 |
| 节拍器 | metronome | 1.0.0 | 40-240 BPM、四拍灯、滴答声 |
| 习惯打卡 | habits | 1.0.0 | 喝水/阅读/运动/早起每日打卡，按天保存 |
| 进制转换 | baseconv | 1.0.0 | 十进制/十六进制/二进制互转 |
| 画板 | sketch | 1.0.0 | 触屏涂鸦、5 色、清空 |

## 发布 / 更新应用

1. 把 `.papp` 放到 `papps/<id>-<version>.papp`；
2. 更新 `xs.json`（同时同步 `catalog.json`/`index.json`）的 `apps` 数组（`downloadUrl` 用本分支
   `https://ghproxy.net/https://raw.githubusercontent.com/systemerror111/penoslite/store/papps/<file>`，
   填写 `sha256`、`size`）；
3. 推送 `store` 分支，笔端商店刷新即可。
"""
io.open(os.path.join(out, "README.md"), "w", encoding="utf-8", newline="\n").write(readme)
print("storebranch built", len(apps), "apps")
print(json.dumps(idx, ensure_ascii=False, indent=1)[:400])
