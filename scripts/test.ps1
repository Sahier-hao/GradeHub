# ============================================================
#  test.ps1
#  编译并运行验收测试。测试使用 build/acceptance-work/ 下的临时数据，
#  不会修改仓库 data/ 中的演示数据。
# ============================================================
$ErrorActionPreference = "Stop"

# 兼容 Windows PowerShell 5.1：统一输出编码为无 BOM UTF-8。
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
$buildDir = Join-Path $root "build"
if (-not (Test-Path $buildDir)) {
    New-Item -ItemType Directory -Path $buildDir | Out-Null
}
Set-Location $root

$relSources = @(
    "tests/acceptance.cpp",
    "src/model/Entities.cpp",
    "src/core/Repository.cpp",
    "src/core/FileIO.cpp",
    "src/core/TextUtil.cpp",
    "src/storage/TextDataStore.cpp",
    "src/data/DemoData.cpp",
    "src/service/AccessGuard.cpp",
    "src/service/AccountService.cpp",
    "src/service/BackupService.cpp",
    "src/service/BatchExportService.cpp",
    "src/service/ImportService.cpp",
    "src/service/ScreenService.cpp",
    "src/service/CompareService.cpp",
    "src/service/DataAdminService.cpp",
    "src/service/AcademicService.cpp",
    "src/service/AuthService.cpp",
    "src/service/ExportService.cpp",
    "src/service/GradeService.cpp",
    "src/service/LogService.cpp",
    "src/service/LoginHistoryService.cpp",
    "src/service/RankingService.cpp",
    "src/service/StatisticsService.cpp",
    "src/service/StudentService.cpp",
    "src/service/TrendService.cpp",
    "src/service/ReportService.cpp",
    "src/service/ReportHtmlUtil.cpp",
    "src/service/ReportCharts.cpp",
    "src/service/ReportTrendHtml.cpp"
)
$sources = $relSources | ForEach-Object { Join-Path $root $_ }

$out = Join-Path $buildDir "acceptance.exe"
Write-Host "正在编译验收测试..."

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
    $objDir = Join-Path $buildDir "obj-test"
    if (-not (Test-Path $objDir)) {
        New-Item -ItemType Directory -Path $objDir | Out-Null
    }
    $rsp = Join-Path $buildDir "msvc-test.rsp"
    $rspLines = @(
        "/nologo",
        "/std:c++14",
        "/utf-8",
        "/EHsc",
        "/O2",
        "/W3",
        "/Fobuild/obj-test/",
        "/Febuild/acceptance.exe"
    ) + $relSources
    [System.IO.File]::WriteAllLines($rsp, $rspLines, $utf8NoBom)
    & cmd /c "`"$vcvars`" >nul && cl @build\msvc-test.rsp"
}

if ($LASTEXITCODE -ne 0) {
    Write-Error "验收测试编译失败，退出码 $LASTEXITCODE"
    exit $LASTEXITCODE
}

if (Test-Path (Join-Path $buildDir "acceptance-work")) {
    Remove-Item -Recurse -Force (Join-Path $buildDir "acceptance-work")
}

& $out
exit $LASTEXITCODE
