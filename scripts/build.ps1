# ============================================================
#  build.ps1
#  编译 GradeHub 控制台程序。要求 MinGW-w64 g++ 在 PATH 中。
# ============================================================
$ErrorActionPreference = "Stop"

$root = Split-Path -Parent $PSScriptRoot
$buildDir = Join-Path $root "build"
if (-not (Test-Path $buildDir)) {
    New-Item -ItemType Directory -Path $buildDir | Out-Null
}

$sources = Get-ChildItem -Path (Join-Path $root "src") -Recurse -Filter *.cpp |
    ForEach-Object { $_.FullName }

$out = Join-Path $buildDir "gradehub.exe"
Write-Host "正在编译 $($sources.Count) 个源文件..."

& g++ -std=c++11 -Wall -Wextra -O2 `
    -finput-charset=UTF-8 -fexec-charset=UTF-8 `
    $sources -o $out

if ($LASTEXITCODE -ne 0) {
    Write-Error "编译失败，退出码 $LASTEXITCODE"
    exit $LASTEXITCODE
}

Write-Host "编译成功: $out"
