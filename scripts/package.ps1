﻿param(
    [string]$Out = ""
)

$ErrorActionPreference = "Stop"
$root = Split-Path -Parent $PSScriptRoot
$workspace = Split-Path -Parent $root
if (-not $Out) {
    $Out = Join-Path $workspace "作业帮词典笔D2-penos-lite-0.14.zip"
}

$stage = Join-Path $env:TEMP ("penos-lite-stage-" + [guid]::NewGuid().ToString("N"))
New-Item -ItemType Directory -Force -Path $stage | Out-Null
try {
    $dest = Join-Path $stage "penos-lite"
    Copy-Item $root $dest -Recurse -Force
    $cache = Join-Path $dest "build\zig-cache"
    if (Test-Path $cache) { Remove-Item $cache -Recurse -Force }

    $toolsDest = Join-Path $stage "tools"
    New-Item -ItemType Directory -Force -Path $toolsDest | Out-Null
    $toolFiles = @(
        "hidefb.c",
        "ai_helper.c",
        "store_get.c",
        "gen-cnfont.py",
        "gen-cjkfont.py"
    )
    foreach ($f in $toolFiles) {
        $src = Join-Path $workspace "tools\$f"
        if (Test-Path $src) { Copy-Item $src $toolsDest -Force }
    }
    $sslSrc = Join-Path $workspace "tools\ssl"
    if (Test-Path $sslSrc) {
        Copy-Item $sslSrc (Join-Path $toolsDest "ssl") -Recurse -Force
    }

    if (Test-Path $Out) { Remove-Item $Out -Force }
    Compress-Archive -Path (Join-Path $stage "penos-lite"), $toolsDest `
        -DestinationPath $Out -CompressionLevel Optimal
    Write-Host ("packaged {0} ({1:N0} bytes)" -f $Out, (Get-Item $Out).Length)
} finally {
    if (Test-Path $stage) { Remove-Item $stage -Recurse -Force }
}
