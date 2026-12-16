# ============================================================
#  test.ps1
#  编译并运行验收测试。测试使用 build/acceptance-work/ 下的临时数据，
#  不会修改仓库 data/ 中的演示数据。
# ============================================================
$ErrorActionPreference = "Stop"

$root = Split-Path -Parent $PSScriptRoot
$buildDir = Join-Path $root "build"
if (-not (Test-Path $buildDir)) {
    New-Item -ItemType Directory -Path $buildDir | Out-Null
}
Set-Location $root

$sources = @(
    "tests/acceptance.cpp",
    "src/model/Entities.cpp",
    "src/core/Repository.cpp",
    "src/core/FileIO.cpp",
    "src/core/TextUtil.cpp",
    "src/storage/TextDataStore.cpp",
    "src/data/DemoData.cpp",
    "src/service/AccountService.cpp",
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
) | ForEach-Object { Join-Path $root $_ }

$out = Join-Path $buildDir "acceptance.exe"
Write-Host "正在编译验收测试..."

& g++ -std=c++11 -Wall -Wextra -O2 `
    -finput-charset=UTF-8 -fexec-charset=UTF-8 `
    $sources -o $out

if ($LASTEXITCODE -ne 0) {
    Write-Error "验收测试编译失败，退出码 $LASTEXITCODE"
    exit $LASTEXITCODE
}

if (Test-Path (Join-Path $buildDir "acceptance-work")) {
    Remove-Item -Recurse -Force (Join-Path $buildDir "acceptance-work")
}

& $out
exit $LASTEXITCODE
