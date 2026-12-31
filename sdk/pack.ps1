param(
    [Parameter(Mandatory = $true)][string]$Src,
    [Parameter(Mandatory = $true)][string]$Out
)

# Pack a directory (manifest.json + payload/ + optional install.sh/uninstall.sh)
# into a .ppk (gzip tar). Requires tar (Windows 10+ has tar.exe).
$ErrorActionPreference = "Stop"
$Src = (Resolve-Path $Src).Path
$manifest = Join-Path $Src "manifest.json"
if (-not (Test-Path $manifest)) { throw "manifest.json not found in $Src" }
$tar = Get-Command tar.exe -ErrorAction SilentlyContinue
if (-not $tar) { $tar = Get-Command tar -ErrorAction SilentlyContinue }
if (-not $tar) { throw "tar not found (install bsdtar or use Linux)" }
$Out = [System.IO.Path]::GetFullPath($Out)
$items = @("manifest.json")
foreach ($n in @("payload", "install.sh", "uninstall.sh")) {
    if (Test-Path (Join-Path $Src $n)) { $items += $n }
}
Push-Location $Src
try {
    if (Test-Path $Out) { Remove-Item $Out -Force }
    & $tar.Source -czf $Out @items
    if ($LASTEXITCODE -ne 0) { throw "tar failed ($LASTEXITCODE)" }
} finally {
    Pop-Location
}
Write-Host ("packed {0} ({1:N0} bytes)" -f $Out, (Get-Item $Out).Length)
