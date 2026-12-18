# ============================================================
#  demo.ps1
#  用固定脚本走一遍六项功能，输出保存到 docs/演示输出.txt。
#  演示使用 build/demo-run/ 下的独立数据，不修改仓库 data/。
# ============================================================
$ErrorActionPreference = "Stop"

# 兼容 Windows PowerShell 5.1：统一管道与控制台为无 BOM UTF-8，
# 避免输出乱码及首行输入带 BOM 导致菜单数字解析失败。
$utf8NoBom = New-Object System.Text.UTF8Encoding($false)
$OutputEncoding = $utf8NoBom
try {
    [Console]::InputEncoding = $utf8NoBom
    [Console]::OutputEncoding = $utf8NoBom
} catch {}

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
$exportDir = "build/demo-run/exports"
$logDir = "build/demo-run/logs"

# 先播种一份干净数据。
& $exe --seed-only --data-dir $dataDir --report-dir $reportDir `
    --export-dir $exportDir --log-dir $logDir | Out-Null
if ($LASTEXITCODE -ne 0) {
    Write-Error "演示数据播种失败，退出码 $LASTEXITCODE"
    exit $LASTEXITCODE
}

$inputLines = @(
    # 教师登录
    "1", "t001", "123456",

    # （二）5 初始统计：软件2602 / 第一学期 / 高等数学
    "5", "2", "1", "1",

    # （二）4 降序排名 -> 快捷切换升序排名（名次保持 1、1、3）-> 0 返回
    "4", "2", "3", "1", "1", "1", "1", "0",

    # （四）2 初始分布报表
    "6", "2", "1", "1",

    # （二）3 连续录入/修正成绩：把学生辛 59 改为 60，输入 0 结束录入
    "1", "2", "1", "1", "20260013", "60", "0",

    # 修正后统计与报表
    "5", "2", "1", "1",
    "6", "2", "1", "1",

    # （五）1 进步榜：第一学期 -> 第二学期（按学期整体）
    "7", "2", "3", "1", "2",

    # （五）1 趋势 HTML（学生辛）
    "4", "20260013",

    # 退出趋势子菜单，返回教师菜单
    "0",

    # （五）2 软件2601 第二学期学业预警（按学期）
    "8", "1", "2",

    # （五）2 软件2601 奖学金评定（按学年）
    "11", "1", "2",

    # （二）2 学生检索与连续多次编辑（编辑完可继续输入学号，输入 0 结束）
    "12", "1", "1", "20260001", "2", "20260001", "", "", "", "0", "0",

    # （二）6 导出学生信息与全科成绩
    "13", "1", "1",
    "13", "2", "2", "1",

    # （二）1 修改密码后恢复
    "14", "123456", "654321", "654321",
    "14", "654321", "123456", "123456",

    # 退出教师登录
    "0",

    # 学生登录，查看个人信息、累计绩点、按学期查看两学期成绩、个人趋势、
    # 导出、登录记录与改密
    "1", "s20260013", "123456",
    "3",
    "4",
    "5", "1",
    "6",
    "7", "123456", "654321", "654321",
    "7", "654321", "123456", "123456",
    "1", "1",
    "1", "2",
    "2",
    "0",

    # 退出系统
    "0"
)

$outputFile = Join-Path $root "docs\演示输出.txt"
$inputLines -join "`n" |
    & $exe --data-dir $dataDir --report-dir $reportDir `
        --export-dir $exportDir --log-dir $logDir |
    Tee-Object -FilePath $outputFile

if ($LASTEXITCODE -ne 0) {
    Write-Error "演示运行失败，退出码 $LASTEXITCODE"
    exit $LASTEXITCODE
}

# 终端提示符本身带尾部空格；样例文件去掉行尾空白，便于 diff/评审。
$outputText = [System.IO.File]::ReadAllText($outputFile)
$outputText = [regex]::Replace(
    $outputText, '[ \t]+(?=\r?$)', '',
    [System.Text.RegularExpressions.RegexOptions]::Multiline
)
$utf8WithBom = New-Object System.Text.UTF8Encoding($true)
[System.IO.File]::WriteAllText($outputFile, $outputText, $utf8WithBom)

Write-Host ""
Write-Host "演示输出已保存: $outputFile"
Write-Host "演示报表目录: $reportDir"
Get-ChildItem $reportDir -Filter *.html | ForEach-Object {
    Write-Host "  - $($_.FullName)"
}
