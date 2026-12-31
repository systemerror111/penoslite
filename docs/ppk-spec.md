# PenOS Lite `.ppk` 安装包规范 v1.0

`.ppk`（PenOS PacKage）是 PenOS Lite 的通用扩展/应用包格式：一个 **gzip 压缩的 tar 归档**，
里面带 `manifest.json`、可选 `payload/`、可选 `install.sh` / `uninstall.sh`。
设备端 `ppk_install.sh` 负责校验、解包、执行安装脚本；同一个安装器也兼容 Xiangsu `.papp`。

## 1. 文件格式

```
<name>.ppk                 # 本质是 .tar.gz（gzip tar）
├── manifest.json          # 必需，UTF-8 JSON
├── payload/               # 可选，整个目录会被复制到安装目录
│   ├── bin/hello          #   可执行文件（armv7l，静态 musl 最佳）
│   └── ...
├── install.sh             # 可选，安装时以 root 执行（cwd=安装目录）
└── uninstall.sh           # 可选，安装后保留在安装目录
```

打包（Windows，需 `tar`）：

```powershell
.\penos-lite\sdk\pack.ps1 -Src .\my-pkg -Out .\my-pkg-1.0.0.ppk
```

Linux 上等效命令（在包目录内）：

```sh
tar -czf my-pkg-1.0.0.ppk manifest.json payload install.sh uninstall.sh
```

> 说明：`manifest.json`、`payload/`、`install.sh`、`uninstall.sh` 必须是归档**顶层**成员，
> 不要多套一层目录。

## 2. manifest.json 字段

```json
{
  "format": "ppk",
  "id": "com.example.hello",
  "version": "1.0.0",
  "name": "Hello",
  "description": "PenOS PPK SDK example",
  "author": "PenOS",
  "entry": "bin/hello",
  "min_panel": "0.5"
}
```

| 字段 | 必填 | 说明 |
| --- | --- | --- |
| `format` | 建议 | 固定 `"ppk"`；缺失时按扩展名 `.ppk` 处理。用于和 `.papp` 区分 |
| `id` | 是 | 包唯一标识，只允许 `A-Z a-z 0-9 . _ -`（例如反向域名 `com.example.hello`） |
| `version` | 是 | 版本号，同样只允许 `A-Z a-z 0-9 . _ -` |
| `name` | 否 | 显示名称（写入注册表、网页展示用） |
| `description` | 否 | 描述 |
| `author` | 否 | 作者 |
| `entry` | 否 | 主入口相对路径（例如 `bin/hello`），SDK 示例里为可执行文件 |
| `min_panel` | 否 | 要求的最低面板版本（目前安装器不拦截，仅约定） |

安装器使用 `sed`/`grep` 从 JSON 文本中提取 `id`/`version`/`name`，
因此这些字段请写成常规的 `"key": "value"` 单行形式（可以在同一行有别的字段，
不要用数组/嵌套对象来存 id/version）。

## 3. 安装结果与路径

| 项目 | 路径 |
| --- | --- |
| 安装目录 | `/sys_data/panel/ppk/<id>/<version>/` |
| 当前版本标记 | `/sys_data/panel/ppk/<id>/current`（内容为版本字符串） |
| 安装注册表 | `/sys_data/panel/ppk/registry.tsv`（`id\tversion\tname\ttime`，追加） |
| 安装日志 | `/sys_data/panel/logs/pack-install.log`（含 install.sh 输出） |
| 安装状态 | `/tmp/pen_pack_status` → `state|id|version|message`（`RUNNING`/`OK`/`FAIL`） |
| 上传缓存目录 | `/sys_data/panel/media/packages/`（Web 上传的 `.ppk`/`.papp` 放这里） |

安装流程：

1. 解包到 `/tmp/pen_pack_x`，校验 `manifest.json` 和 id/version 字符集；
2. `payload/` 内容复制到 `/sys_data/panel/ppk/<id>/<version>/`；
3. 若有 `install.sh`，以 **root** 在安装目录执行，环境变量：
   `PENOS_ROOT=/sys_data/panel`、`PPK_DIR=<安装目录>`、`PPK_ID=<id>`、`PPK_VERSION=<version>`；
4. 写 `current`、注册表，删除临时目录，状态写 `OK`。

**升级** = 安装同 `id` 的更高 `version`：新目录独立存在，`current` 指向新版本；
旧版本目录保留，可手动清理。

## 4. 安装入口

- **笔端**：`应用 → 终端`，输入 `sh /sys_data/panel/ppk_install.sh /sys_data/panel/media/packages/xxx.ppk`；
- **网页**：`系统 → 安装扩展包（.ppk / .papp）`，选择文件 → 上传并安装；状态自动刷新；
- **API**：
  - 上传：`POST /api/upload?dir=packages&name=<file>`（body 为文件原始字节）；
  - 安装：`POST /api/pack/install?name=<file>`；
  - 状态：`GET /api/pack/status` → `{"busy":false,"status":"OK|com.example.hello|1.0.0|ppk installed"}`。

## 5. `.papp` 兼容

`.papp`（Xiangsu 应用包，`manifest.json` + `payload/app` + 可选 `payload/icon.rgb`、`payload/widgets/`）
可直接用同一安装器安装：

- 判定：扩展名为 `.papp`，或 manifest 不是 `"format":"ppk"` 且存在 `payload/app` 且无 `install.sh`；
- 安装位置：`/sys_data/panel/apps/<id>/<version>/`（与商店应用一致）；
- 同时更新 `apps/<id>/current`、`manifest.json`、`data/` 目录；
- 安装完成后面板会重新扫描应用列表，应用页自动出现新图标。

## 6. SDK

头文件：`penos-lite/sdk/penos_sdk.h`（header-only，POSIX C，可直接用 zig 静态编译）。
提供：

- `penos_dir()`：当前包安装目录（`PPK_DIR` 或 `/sys_data/panel/ppk/<id>/current`）；
- `penos_log(msg)`：写 `/sys_data/panel/logs/<id>.log`；
- `penos_notify(text)`：调 `POST /api/push` 在笔端弹通知；
- `penos_http(method, path, ctype, body, out, n)`：访问本机面板 HTTP API（`/api/status` 等）；
- `penos_state_set/get(key, ...)`：简单持久化键值（`/sys_data/panel/config/sdk_<key>`）；
- `penos_status(buf, n)`：读取 `/api/status`。

编译示例（armv7l 静态 musl）：

```powershell
$zig = ".\tools\zig\zig-x86_64-windows-0.17.1\zig.exe"
& $zig cc -target arm-linux-musleabi -O2 -static `
  -DPENOS_PPK_ID='"com.example.hello"' `
  -I .\penos-lite\sdk `
  -o .\penos-lite\sdk\example\payload\bin\hello `
  .\penos-lite\sdk\example\hello.c
```

生成 `.ppk`：

```powershell
.\penos-lite\sdk\pack.ps1 -Src .\penos-lite\sdk\example -Out .\hello-1.0.0.ppk
```

示例包结构见 `sdk/example/`：`manifest.json`、`payload/bin/hello`、`install.sh`（把 `hello`
链接到 `/sys_data/panel/bin/hello`）。

## 7. 限制与安全

- **无签名校验**：当前只校验 manifest 与 id/version 字符集，不验签/不校验哈希。任何人都能改包，
  生产环境请自行在 `install.sh` 中校验或后续扩展签名字段；
- **root 权限**：安装脚本以 root 执行，可写 `/sys_data/panel`、`/data` 等；请只安装可信包；
- **大小/超时**：Web 上传走面板 HTTP（默认限制 64MB 以内的请求体），终端命令有 15 秒超时；
- **架构**：笔是 armv7l（ARMv7, glibc 2.25）；SDK 示例建议编译静态 musl，避免依赖设备 glibc 版本。
