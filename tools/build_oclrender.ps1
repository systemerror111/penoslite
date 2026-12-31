$ErrorActionPreference = "Stop"
$root = Split-Path -Parent $PSScriptRoot
$zig = Join-Path $root "tools\zig\zig-x86_64-windows-0.17.1\zig.exe"
$src = Join-Path $root "tools\src"
$lh = Join-Path $src "litehtml-0.5"
$qjs = Join-Path $src "quickjs-2024-01-13"
$gumbo = Join-Path $lh "src\gumbo"
$our = Join-Path $src "oclrender"
$obj = Join-Path $root "tools\oclbuild"
$out = Join-Path $root "penos-lite\build\oclrender"
New-Item -ItemType Directory -Force $obj | Out-Null
$env:ZIG_GLOBAL_CACHE_DIR = Join-Path $root "tools\zig-cache"
$env:ZIG_LOCAL_CACHE_DIR = Join-Path $root "penos-lite\build\zig-cache"

$css = Get-Content (Join-Path $lh "include\master.css") -Raw -Encoding UTF8
$hdr = "static const char master_css[] = R`"CSS(" + $css + ")CSS`";`n"
[IO.File]::WriteAllText((Join-Path $our "master_css.h"), $hdr, (New-Object Text.UTF8Encoding($false)))

$target = "arm-linux-musleabi"
$cc = @("-target", $target, "-O2", "-D_GNU_SOURCE", "-include", (Join-Path $our "qjs_ver.h"),
        "-DFE_DOWNWARD=0x400", "-DFE_UPWARD=0x800", "-DFE_TOWARDZERO=0xc00",
        "-I", $gumbo, "-I", $qjs)
function NeedBuild($o, $srcFile) {
    if (!(Test-Path $o)) { return $true }
    return (Get-Item $o).LastWriteTime -lt (Get-Item $srcFile).LastWriteTime
}
$cobjs = @()
foreach ($f in (Get-ChildItem (Join-Path $gumbo "*.c"))) {
    $o = Join-Path $obj ("g_" + $f.BaseName + ".o")
    if (NeedBuild $o $f.FullName) {
        & $zig cc @cc -c $f.FullName -o $o
        if ($LASTEXITCODE -ne 0) { throw "gumbo compile failed: $($f.Name)" }
    }
    $cobjs += $o
}
foreach ($name in @("cutils.c", "libregexp.c", "libunicode.c", "libbf.c", "quickjs.c")) {
    $o = Join-Path $obj ("q_" + $name + ".o")
    $qf = Join-Path $qjs $name
    if (NeedBuild $o $qf) {
        $fo = & $zig cc @cc -c $qf -o $o 2>&1
        if ($LASTEXITCODE -ne 0) { Write-Host ($fo | Select-Object -First 8 | Out-String); throw "quickjs compile failed: $name" }
    }
    $cobjs += $o
}
Write-Host "C objects: $($cobjs.Count)"

$cxxflags = @("-target", $target, "-O2", "-std=c++17",
              "-I", (Join-Path $lh "src"), "-I", (Join-Path $lh "include"), "-I", $gumbo,
              "-include", (Join-Path $our "qjs_ver.h"),
              "-I", (Join-Path $root "penos-lite\src"), "-I", $our)
$cppobjs = @()
foreach ($f in (Get-ChildItem (Join-Path $lh "src\*.cpp"))) {
    $o = Join-Path $obj ("lh_" + $f.BaseName + ".o")
    if (NeedBuild $o $f.FullName) {
        $outf = & $zig c++ @cxxflags -c $f.FullName -o $o 2>&1
        if ($LASTEXITCODE -ne 0) { Write-Host ($outf | Select-Object -First 12 | Out-String); throw "litehtml compile failed: $($f.Name)" }
    }
    $cppobjs += $o
}
Write-Host "litehtml objects: $($cppobjs.Count)"

$tout = & $zig c++ @cxxflags -c (Join-Path $our "oclrender.cpp") -o (Join-Path $obj "oclrender.o") 2>&1
if ($LASTEXITCODE -ne 0) { Write-Host ($tout | Select-Object -First 30 | Out-String); throw "oclrender compile failed" }
$cppobjs += (Join-Path $obj "oclrender.o")

& $zig c++ -target $target -O2 -static -s -o $out @cppobjs @cobjs -lm
if ($LASTEXITCODE -ne 0) { throw "link failed" }
Get-Item $out | Select-Object Name, Length
