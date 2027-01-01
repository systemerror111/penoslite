# 作业帮词典笔 D2 · PenOS Lite 刷入教程

适用：**作业帮词典笔 D2**（LomboTech N7，Linux 4.19，armv7l，glibc 2.25，560×170 屏）。
PenOS Lite 只写 `/data/pre_run.sh`、`/sys_data/panel/**`、`/tmp`，**不刷 bootloader、不改系统分区**，
可通过网页「系统 → 彻底恢复原厂」或手动删除钩子还原。

---

## 0. 准备

- Windows 10/11 电脑（或装有 ADB 的 macOS/Linux）
- 数据线（能识别 ADB 的 USB 线）；笔电量 > 50%
- 解压 `作业帮词典笔D2-penos-lite-0.13.zip`（包含 `penos-lite/` 和 `tools/`）
- ADB 工具（`adb.exe` 及 `AdbWinApi.dll`、`AdbWinUsbApi.dll`；Windows 用 `platform-tools` 即可）

> 本机 SSH 已配置 `git@github.com:systemerror111/penoslite.git` 仅用于源码推送，刷入不需要。

## 1. 连接笔

打开笔的 **开发者选项 / USB 调试**（或直接连电脑；设备默认 adb 为 root）。
在解压目录打开 PowerShell：

```powershell
.\adb.exe devices
# 期望输出：0123456789   device
```

如果显示 `unauthorized`：在笔上确认 USB 调试授权；如果 `offline`：重插 USB 或执行
`adb kill-server; adb start-server`。

## 2. 刷入（方式一：脚本，推荐）

```powershell
powershell -NoProfile -ExecutionPolicy Bypass -File .\penos-lite\scripts\install.ps1
```

脚本会：
1. 把 `penos-lite/build/` 下的 `panel`、`oclrender`、`imgdec`、`ai_helper`、`store_get`、
   `libhidefb.so` 推送到笔的 `/tmp/penos-lite`；
2. 推送 `web/index.html` 及 `scripts/` 下的 `pre_run.sh`、`install-device.sh`、`ocl_install.sh`、
   `ppk_install.sh`、`store_install.sh`、`ne_play.sh` 等；
3. 在笔上执行 `sh /tmp/penos-lite/install.sh`（末尾应看到 `INSTALL_OK`）；
4. 自动重启（等 15~30 秒）。

> 如果 `install.ps1` 卡住或超时，直接用下面的手动方式。

## 3. 刷入（方式二：手动 ADB）

```powershell
adb shell "mkdir -p /tmp/penos-lite"
adb push penos-lite\build\panel            /tmp/penos-lite/panel
adb push penos-lite\build\oclrender        /tmp/penos-lite/oclrender
adb push penos-lite\build\imgdec           /tmp/penos-lite/imgdec
adb push penos-lite\build\ai_helper        /tmp/penos-lite/ai_helper
adb push penos-lite\build\store_get        /tmp/penos-lite/store_get
adb push penos-lite\build\libhidefb.so     /tmp/penos-lite/libhidefb.so
adb push penos-lite\web\index.html         /tmp/penos-lite/index.html
adb push penos-lite\scripts\install-device.sh /tmp/penos-lite/install.sh
adb push penos-lite\scripts\pre_run.sh     /tmp/penos-lite/pre_run.sh
adb push penos-lite\scripts\ocl_install.sh /tmp/penos-lite/ocl_install.sh
adb push penos-lite\scripts\ppk_install.sh /tmp/penos-lite/ppk_install.sh
adb push penos-lite\scripts\store_install.sh /tmp/penos-lite/store_install.sh
adb push penos-lite\scripts\ne_play.sh     /tmp/penos-lite/ne_play.sh
adb push penos-lite\scripts\boot.sh        /tmp/penos-lite/boot.sh
adb push penos-lite\scripts\S65usb-gadget  /tmp/penos-lite/S65usb-gadget
adb shell "sh /tmp/penos-lite/install.sh"     # 期望最后一行：INSTALL_OK
adb reboot
```

> **重要**：`/tmp` 在重启后会被清空。每次刷入前都要把上面整组文件重新 push 一遍，再执行 `install.sh`。

## 4. 刷入后首次使用

1. 笔开机后进入 PenOS Lite；**默认主页时钟页**会显示笔的 IP:端口（如 `192.168.31.61:8080`）。
   - 若笔没有连 WiFi：在笔端「设置 → WiFi」或在原厂系统连一次 WiFi；
   - 若屏幕已息屏：**双击屏幕**或用电源键唤醒；
2. 手机/电脑连接**与笔相同的 WiFi**，浏览器打开 `http://<笔屏上的 IP>:8080`；
3. 网页「设置」可改：亮度/音量、自动息屏（默认 10 秒，0=关闭）、锁屏开关、时钟颜色、
   主页自定义内容、字体上传、OCL 表盘（时钟/锁屏）、应用/文件/音乐/终端等；
4. 笔端主页：**上滑**进入小组件、**下滑**控制中心、**左滑**进入应用页（功能+应用统一卡片）、
   应用页里可进设置/文件/商店/终端/管理/游戏等。

### 关于「设置模式」临时 WiFi

需求中的「笔端打开设置模式 → 创建临时 WiFi（8 位数字密码显示在屏幕）→ 手机连接后自动弹出 WebUI」
**0.13 尚未实现**：设备系统只有 `udhcpd`，没有 `hostapd/dnsmasq/iw`，WiFi 驱动 AP 模式未验证，
且 captive portal 自动弹窗还需要 DHCP/DNS 劫持/HTTP 重定向。当前使用方式仍是「同一 WiFi 下打开 WebUI」。
后续会评估交叉编译 hostapd + 自建 DNS/DHCP 或离线二维码等替代方案。

## 5. 恢复原厂

- **一次性进入原厂**：网页「系统 → 切回原厂 / 重启到原厂」（仅本次启动原厂，下次回 PenOS；
  也可在笔端应用页点「原厂」）；
- **彻底恢复原厂**：网页「系统 → 彻底恢复原厂（删除钩子）」，会删除 `/data/pre_run.sh` 并重启，
  之后永久进入原厂系统（`/sys_data/panel` 数据保留，可用 ADB 重新刷回）；
- 手动：`adb shell "rm -f /data/pre_run.sh" && adb reboot`（重启后即原厂；需要 PenOS 时重新刷入）。

## 6. 常见问题

| 现象 | 处理 |
| --- | --- |
| 网页打不开 | 确认手机与笔在同一 WiFi、IP 正确（笔屏首页/时钟页显示）；笔自动息屏会关 WiFi 相关刷新，双击唤醒；确认没被 PIN 锁屏 |
| 安装脚本卡住 / 没反应 | 用「方式二」手动 push 全部文件后 `sh /tmp/penos-lite/install.sh`，看是否输出 `INSTALL_OK` |
| 装完没变化 | 检查 `/tmp/penos-lite` 是否在重启后被清空（必须重推全部文件）；确认 `install.sh` 输出 `INSTALL_OK` 后重启 |
| 应用独占触摸，面板不响应 | 网页「系统 → 关闭前台应用」，或返回键退出；长按电源+返回截图 |
| 时钟/文字显示异常 | 网页「设置 → 字体 → 恢复默认」或重新刷入；本版默认 HarmonyOS Sans SC Black 抗锯齿字库 |
| 屏幕 10 秒自动黑 | 网页「设置 → 自动息屏」改大或设 0 关闭；笔端「设置」顶部也有息屏开关 |
| 相机 / OCR / 中文输入法 | 本版未实现，见 README 已知限制 |
| ADB 离线 | 重插 USB、`adb kill-server` 再 `adb devices`；部分电脑需安装笔的 ADB 驱动 |

## 7. 安全提示

- 网页无登录、API Key 明文存于 `/sys_data/panel/config/settings`，请只在可信 WiFi 使用；
- 刷入会覆盖 `/data/pre_run.sh`（首次会备份到 `/sys_data/panel/pre_run.sh.before`）；
- 不要执行 `fastboot`/分区写入操作；PenOS Lite 全程只在用户数据区活动，恢复原厂不会丢原厂系统。
