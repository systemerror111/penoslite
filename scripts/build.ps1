param(
    [string]$Zig = "",
    [string]$Target = "arm-linux-musleabi"
)

$ErrorActionPreference = "Continue"
$root = Split-Path -Parent $PSScriptRoot

# Zig's default cache is under %LOCALAPPDATA%; keep it inside the project so it
# works in restricted environments too.
$env:ZIG_GLOBAL_CACHE_DIR = Join-Path $root "..\tools\zig-cache"
$env:ZIG_LOCAL_CACHE_DIR = Join-Path $root "build\zig-cache"
New-Item -ItemType Directory -Force -Path $env:ZIG_GLOBAL_CACHE_DIR, $env:ZIG_LOCAL_CACHE_DIR | Out-Null

if (-not $Zig) {
    $searchRoots = @(
        (Join-Path $root "..\tools"),
        (Join-Path $root "tools")
    )
    $candidates = @()
    foreach ($dir in $searchRoots) {
        if (Test-Path $dir) {
            $candidates += Get-ChildItem -Path $dir -Recurse -Filter "zig.exe" -ErrorAction SilentlyContinue |
                Select-Object -ExpandProperty FullName
        }
    }
    if ($candidates.Count -eq 0) {
        throw "zig.exe not found. Extract Zig into tools\zig, or pass -Zig <path>."
    }
    $Zig = $candidates[0]
}

Write-Host "Zig:  $Zig"
Write-Host "Target: $Target"

$outDir = Join-Path $root "build"
New-Item -ItemType Directory -Force -Path $outDir | Out-Null
$src = Join-Path $root "src\panel.c"
$bin = Join-Path $outDir "panel"

& $Zig cc -target $Target -O2 -static -o $bin $src
if ($LASTEXITCODE -ne 0) {
    throw "zig cc failed with exit code $LASTEXITCODE"
}
if (-not (Test-Path $bin)) {
    throw "build did not produce $bin"
}

$fi = Get-Item $bin
Write-Host ("built {0} ({1:N0} bytes)" -f $bin, $fi.Length)

# glibc-2.25 ARM preload used to hide the stock app's framebuffer.
$hideSrc = Join-Path $root "..\tools\hidefb.c"
$hideOut = Join-Path $outDir "libhidefb.so"
if (Test-Path $hideSrc) {
    & $Zig cc -target arm-linux-gnueabihf.2.25 -shared -fPIC -O2 -o $hideOut $hideSrc -ldl
    if ($LASTEXITCODE -ne 0) {
        throw "zig cc (libhidefb.so) failed with exit code $LASTEXITCODE"
    }
    $hi = Get-Item $hideOut
    Write-Host ("built {0} ({1:N0} bytes)" -f $hideOut, $hi.Length)
}

# HTTPS POST helper for pen-side DeepSeek (links the device's OpenSSL 1.1).
$aiSrc = Join-Path $root "..\tools\ai_helper.c"
$aiOut = Join-Path $outDir "ai_helper"
$sslDir = Join-Path $root "..\tools\ssl"
if ((Test-Path $aiSrc) -and (Test-Path $sslDir)) {
    & $Zig cc -target arm-linux-gnueabihf.2.25 -O2 -o $aiOut $aiSrc -L $sslDir -lssl -lcrypto -ldl
    if ($LASTEXITCODE -ne 0) {
        throw "zig cc (ai_helper) failed with exit code $LASTEXITCODE"
    }
    $ai = Get-Item $aiOut
    Write-Host ("built {0} ({1:N0} bytes)" -f $aiOut, $ai.Length)
}

# Image decoder helper for the on-pen image viewer (libturbojpeg + libz via dlopen).
$imgSrc = Join-Path $root "..\tools\imgdec.c"
$imgOut = Join-Path $outDir "imgdec"
if (Test-Path $imgSrc) {
    & $Zig cc -target arm-linux-gnueabihf.2.25 -O2 -o $imgOut $imgSrc -ldl
    if ($LASTEXITCODE -ne 0) {
        throw "zig cc (imgdec) failed with exit code $LASTEXITCODE"
    }
    $ii = Get-Item $imgOut
    Write-Host ("built {0} ({1:N0} bytes)" -f $imgOut, $ii.Length)
}

# HTTPS GET helper for the custom PenOS Lite app store (Xiangsu catalog API).
$storeSrc = Join-Path $root "..\tools\store_get.c"
$storeOut = Join-Path $outDir "store_get"
if ((Test-Path $storeSrc) -and (Test-Path $sslDir)) {
    & $Zig cc -target arm-linux-gnueabihf.2.25 -O2 -o $storeOut $storeSrc -L $sslDir -lssl -lcrypto -ldl
    if ($LASTEXITCODE -ne 0) {
        throw "zig cc (store_get) failed with exit code $LASTEXITCODE"
    }
    $si = Get-Item $storeOut
    Write-Host ("built {0} ({1:N0} bytes)" -f $storeOut, $si.Length)
}
