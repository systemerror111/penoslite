param(
    [string]$Adb = "",
    [string]$Serial = "",
    [switch]$Restore,
    [switch]$NoReboot,
    [switch]$Force
)

$ErrorActionPreference = "Continue"
$root = Split-Path -Parent $PSScriptRoot

if (-not $Adb) {
    $candidates = @(
        (Join-Path $root "..\adb.exe"),
        (Join-Path $PSScriptRoot "..\..\adb.exe")
    )
    foreach ($c in $candidates) {
        if (Test-Path $c) { $Adb = $c; break }
    }
    if (-not $Adb) {
        $cmd = Get-Command adb -ErrorAction SilentlyContinue
        if ($cmd) { $Adb = $cmd.Source }
    }
}
if (-not $Adb) {
    throw "adb not found. Pass -Adb <path> or add adb to PATH."
}

function Invoke-Adb {
    param([Parameter(ValueFromRemainingArguments = $true)][string[]]$Rest)
    if ($script:SerialVal) {
        & $script:AdbPath -s $script:SerialVal @Rest
    } else {
        & $script:AdbPath @Rest
    }
}

$script:AdbPath = $Adb

if (-not $Serial) {
    $devOut = (& $script:AdbPath devices 2>$null) -join "`n"
    $serials = @()
    foreach ($line in ($devOut -split "`r?`n")) {
        if ($line -match '^\s*(\S+)\s+device\s*$') { $serials += $Matches[1] }
    }
    if ($serials.Count -eq 0) {
        throw "No adb device online. Check the USB cable and ADB debugging."
    }
    if ($serials.Count -gt 1) {
        throw "Multiple devices: $($serials -join ', '). Pass -Serial <serial>."
    }
    $Serial = $serials[0]
}
$script:SerialVal = $Serial
Write-Host "Device: $Serial"

if ($Restore) {
    Write-Host "Removing /data/pre_run.sh and rebooting..."
    Invoke-Adb shell "rm -f /data/pre_run.sh; sync; reboot" 2>$null | Out-Null
    Write-Host "Restore requested. The pen will boot the stock system."
    exit 0
}

$cpu = (Invoke-Adb shell "cat /proc/cpuinfo" 2>$null | Out-String)
if ($cpu -notmatch "LomboTech-N7" -and -not $Force) {
    throw "This does not look like a LomboTech-N7 dictionary pen. Use -Force to override."
}

$panel = Join-Path $root "build\panel"
if (-not (Test-Path $panel)) {
    throw "Missing $panel. Run scripts\build.ps1 first."
}
$files = [ordered]@{
    "panel"          = $panel
    "index.html"     = (Join-Path $root "web\index.html")
    "pre_run.sh"     = (Join-Path $root "scripts\pre_run.sh")
    "boot.sh"        = (Join-Path $root "scripts\boot.sh")
    "S65usb-gadget"  = (Join-Path $root "scripts\S65usb-gadget")
    "install.sh"     = (Join-Path $root "scripts\install-device.sh")
    "libhidefb.so"   = (Join-Path $root "build\libhidefb.so")
    "ai_helper"      = (Join-Path $root "build\ai_helper")
    "imgdec"         = (Join-Path $root "build\imgdec")
"oclrender"      = (Join-Path $root "build\oclrender")
    "store_get"      = (Join-Path $root "build\store_get")
    "store_install.sh" = (Join-Path $root "scripts\store_install.sh")
    "ne_play.sh"     = (Join-Path $root "scripts\ne_play.sh")
    "ppk_install.sh" = (Join-Path $root "scripts\ppk_install.sh")
    "pen-calc-1.0.2.papp"         = (Join-Path $root "apps\pen-calc-1.0.2.papp")
    "pen-wordcard-1.0.2.papp"     = (Join-Path $root "apps\pen-wordcard-1.0.2.papp")
    "pen-asia.xiangsu.bili-1.3.1.papp" = (Join-Path $root "apps\pen-asia.xiangsu.bili-1.3.1.papp")
}
foreach ($k in $files.Keys) {
    if (-not (Test-Path $files[$k])) { throw "Missing $($files[$k])" }
}

Write-Host "Staging files on device..."
Invoke-Adb shell "rm -rf /tmp/penos-lite; mkdir -p /tmp/penos-lite" | Out-Null
foreach ($k in $files.Keys) {
    Invoke-Adb push $files[$k] "/tmp/penos-lite/$k" | Out-Null
}

Write-Host "Installing..."
$instOut = (Invoke-Adb shell "sh /tmp/penos-lite/install.sh" 2>&1 | Out-String)
Write-Host $instOut
if ($instOut -notmatch "INSTALL_OK") {
    throw "Install did not report INSTALL_OK"
}

if ($NoReboot) {
    Write-Host "Installed. Reboot the pen to boot PenOS Lite."
    exit 0
}

Write-Host "Rebooting..."
Invoke-Adb reboot 2>$null | Out-Null

$deadline = (Get-Date).AddSeconds(120)
$back = $false
while ((Get-Date) -lt $deadline) {
    Start-Sleep -Seconds 2
    $out = (& $script:AdbPath devices 2>$null) -join "`n"
    if ($out -match '\s+device\b') { $back = $true; break }
}

if ($back) {
    Write-Host "Device is back on adb. Waiting for WiFi/panel..."
    Start-Sleep -Seconds 15
    $ifc = (Invoke-Adb shell "ifconfig wlan0" 2>$null | Out-String)
    if ($ifc -match 'inet addr:(\d+\.\d+\.\d+\.\d+)') {
        Write-Host ("Open in your phone browser: http://{0}:8080" -f $Matches[1])
    } else {
        Write-Host "adb is back, but no wlan0 IP yet. Check the pen screen or retry in a few seconds."
    }
} else {
    Write-Host "adb did not come back within 120s. Check the pen screen / cable."
}
if ($back) { exit 0 } else { exit 1 }
