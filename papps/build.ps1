$ErrorActionPreference = "Stop"
$root = Split-Path -Parent $PSScriptRoot      # penos-lite
$ws = Split-Path -Parent $root                # workspace
$zig = Join-Path $ws "tools\zig\zig-x86_64-windows-0.17.1\zig.exe"
$py = "C:\Users\zhuzhu\.dsh\dsh-runtimes\dsh-primary-runtime\dependencies\python\python.exe"
if (-not (Test-Path $zig)) { $zig = "zig" }
if (-not (Test-Path $py)) { $py = "python" }
$apps = @("stopwatch", "timer", "unitconvert", "sysinfo", "calendar", "worldclock", "metronome", "habits", "baseconv", "sketch")
$dist = Join-Path $PSScriptRoot "dist"
New-Item -ItemType Directory -Force $dist | Out-Null
$build = Join-Path $PSScriptRoot "build"
New-Item -ItemType Directory -Force $build | Out-Null
$env:ZIG_GLOBAL_CACHE_DIR = Join-Path $ws "tools\zig-cache"
$env:ZIG_LOCAL_CACHE_DIR = Join-Path $root "build\zig-cache"
foreach ($id in $apps) {
    $src = Join-Path $PSScriptRoot $id
    $stage = Join-Path $build $id
    $payload = Join-Path $stage "payload"
    New-Item -ItemType Directory -Force $payload | Out-Null
    $main = Join-Path $src "main.c"
    $appOut = Join-Path $payload "app"
    & $zig cc -target arm-linux-musleabi -O2 -static -I (Join-Path $root "sdk") -o $appOut $main
    if ($LASTEXITCODE -ne 0) { throw "compile failed: $id" }
    & $py (Join-Path $PSScriptRoot "icons.py") $id (Join-Path $payload "icon.rgb") | Out-Null
    if ($LASTEXITCODE -ne 0) { throw "icon failed: $id" }
    Copy-Item (Join-Path $src "manifest.json") (Join-Path $stage "manifest.json") -Force
    $out = Join-Path $dist ("$id-1.0.0.papp")
    if (Test-Path $out) { Remove-Item $out -Force }
    Push-Location $stage
    try {
        tar.exe -czf $out manifest.json payload
        if ($LASTEXITCODE -ne 0) { throw "tar failed: $id" }
    } finally { Pop-Location }
    $sz = (Get-Item $out).Length
    Write-Host ("packed {0} ({1:N0} bytes)" -f $out, $sz)
}
