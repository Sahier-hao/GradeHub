# ============================================================
#  build.ps1
#  编译 GradeHub 控制台程序。优先使用 MinGW-w64 g++，
#  不可用时自动回退到本机 Visual Studio MSVC (cl.exe)。
# ============================================================
$ErrorActionPreference = "Stop"

$utf8NoBom = New-Object System.Text.UTF8Encoding($false)
$OutputEncoding = $utf8NoBom
try {
    [Console]::OutputEncoding = $utf8NoBom
} catch {}

function Test-GppAvailable {
    if (-not (Get-Command g++ -ErrorAction SilentlyContinue)) {
        return $false
    }
    try {
        $null = & g++ --version 2>$null
        return ($LASTEXITCODE -eq 0)
    } catch {
        return $false
    }
}

function Find-VcVars64 {
    $vswhere = "${env:ProgramFiles(x86)}\Microsoft Visual Studio\Installer\vswhere.exe"
    if (Test-Path $vswhere) {
        $inst = & $vswhere -latest -products * -requires Microsoft.VisualStudio.Component.VC.Tools.x86.x64 -property installationPath 2>$null
        if ($inst) {
            $candidate = Join-Path $inst "VC\Auxiliary\Build\vcvars64.bat"
            if (Test-Path $candidate) { return $candidate }
        }
    }
    $fallback = @(
        "C:\Program Files\Microsoft Visual Studio\2022\Community\VC\Auxiliary\Build\vcvars64.bat",
        "C:\Program Files\Microsoft Visual Studio\2022\Professional\VC\Auxiliary\Build\vcvars64.bat",
        "C:\Program Files\Microsoft Visual Studio\2022\Enterprise\VC\Auxiliary\Build\vcvars64.bat",
        "C:\Program Files\Microsoft Visual Studio\2022\BuildTools\VC\Auxiliary\Build\vcvars64.bat"
    )
    foreach ($p in $fallback) {
        if (Test-Path $p) { return $p }
    }
    return $null
}

$root = Split-Path -Parent $PSScriptRoot
Set-Location $root

$buildDir = Join-Path $root "build"
if (-not (Test-Path $buildDir)) {
    New-Item -ItemType Directory -Path $buildDir | Out-Null
}

$sources = Get-ChildItem -Path (Join-Path $root "src") -Recurse -Filter *.cpp |
    ForEach-Object { $_.FullName }

$out = Join-Path $buildDir "gradehub.exe"
Write-Host "正在编译 $($sources.Count) 个源文件..."

if (Test-GppAvailable) {
    & g++ -std=c++11 -Wall -Wextra -O2 `
        -finput-charset=UTF-8 -fexec-charset=UTF-8 `
        $sources -o $out
} else {
    $vcvars = Find-VcVars64
    if (-not $vcvars) {
        Write-Error "未找到可用的 g++，也未检测到 Visual Studio MSVC 编译器。"
        exit 1
    }
    Write-Host "未检测到可用的 g++，自动使用 MSVC 编译..."
    $objDir = Join-Path $buildDir "obj-app"
    if (-not (Test-Path $objDir)) {
        New-Item -ItemType Directory -Path $objDir | Out-Null
    }
    $relSources = Get-ChildItem -Path "src" -Recurse -Filter *.cpp |
        ForEach-Object { $_.FullName.Substring($root.Length + 1) }
    $rsp = Join-Path $buildDir "msvc-app.rsp"
    $rspLines = @(
        "/nologo",
        "/std:c++14",
        "/utf-8",
        "/EHsc",
        "/O2",
        "/W3",
        "/Fobuild/obj-app/",
        "/Febuild/gradehub.exe"
    ) + $relSources
    [System.IO.File]::WriteAllLines($rsp, $rspLines, $utf8NoBom)
    & cmd /c "`"$vcvars`" >nul && cl @build\msvc-app.rsp"
}

if ($LASTEXITCODE -ne 0) {
    Write-Error "编译失败，退出码 $LASTEXITCODE"
    exit $LASTEXITCODE
}

Write-Host "编译成功: $out"
