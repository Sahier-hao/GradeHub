# ============================================================
#  demo.ps1
#  用固定脚本走一遍六项功能，输出保存到 docs/演示输出.txt。
#  演示使用 build/demo-run/ 下的独立数据，不修改仓库 data/。
# ============================================================
$ErrorActionPreference = "Stop"

$root = Split-Path -Parent $PSScriptRoot
Set-Location $root

$exe = Join-Path $root "build\gradehub.exe"
if (-not (Test-Path $exe)) {
    Write-Error "未找到 $exe，请先运行 scripts/build.ps1"
    exit 1
}

$demoRoot = Join-Path $root "build\demo-run"
if (Test-Path $demoRoot) {
    Remove-Item -Recurse -Force $demoRoot
}
New-Item -ItemType Directory -Path $demoRoot | Out-Null

# 传给 exe 的路径保持相对 ASCII，避免 Windows 中文绝对路径经 argv 的
# ANSI 代码页转换后失真。
$dataDir = "build/demo-run/data"
$reportDir = "build/demo-run/reports"

# 先播种一份干净数据。
& $exe --seed-only --data-dir $dataDir --report-dir $reportDir | Out-Null
if ($LASTEXITCODE -ne 0) {
    Write-Error "演示数据播种失败，退出码 $LASTEXITCODE"
    exit $LASTEXITCODE
}

$inputLines = @(
    # 教师登录
    "1", "t001", "123456",

    # （二）5 初始统计：软件2602 / 期中 / 数学
    "3", "2", "1", "1",

    # （二）4 降序排名
    "2", "2", "1", "3", "1", "1",

    # （二）4 升序排名（名次保持 1、1、3）
    "2", "2", "1", "3", "1", "2",

    # （四）2 初始分布报表
    "4", "2", "1", "1",

    # （二）3 把学生辛 59 改为 60
    "1", "2", "1", "1", "20260013", "60",

    # 修正后统计与报表
    "3", "2", "1", "1",
    "4", "2", "1", "1",

    # （五）1 进步榜：期中 -> 期末
    "5", "2", "1", "3", "1", "2",

    # （五）1 趋势 HTML（学生辛）
    "4", "20260013",

    # 返回教师菜单并退出登录
    "0", "0",

    # 学生登录，查看修正后的成绩与个人趋势
    "1", "s20260013", "123456",
    "1", "1",
    "2", "1",
    "0",

    # 退出系统
    "0"
)

$outputFile = Join-Path $root "docs\演示输出.txt"
$inputLines -join "`n" |
    & $exe --data-dir $dataDir --report-dir $reportDir |
    Tee-Object -FilePath $outputFile

if ($LASTEXITCODE -ne 0) {
    Write-Error "演示运行失败，退出码 $LASTEXITCODE"
    exit $LASTEXITCODE
}

Write-Host ""
Write-Host "演示输出已保存: $outputFile"
Write-Host "演示报表目录: $reportDir"
Get-ChildItem $reportDir -Filter *.html | ForEach-Object {
    Write-Host "  - $($_.FullName)"
}
