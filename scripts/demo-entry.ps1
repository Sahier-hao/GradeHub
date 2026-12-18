# ============================================================
#  demo-entry.ps1
#  连续录入演示：使用 build/entry-demo/ 的独立数据，
#  先把软件2601 第一学期高等数学的学生甲、乙、丙设为未录入，
#  再自动连续录入三名学生的成绩，输出保存到 docs/连续录入演示输出.txt。
#  不会修改仓库 data/ 中的正式演示数据。
# ============================================================
$ErrorActionPreference = "Stop"

# 兼容 Windows PowerShell 5.1：统一管道与控制台为无 BOM UTF-8。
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

$demoRoot = Join-Path $root "build\entry-demo"
if (Test-Path $demoRoot) {
    Remove-Item -Recurse -Force $demoRoot
}
New-Item -ItemType Directory -Path $demoRoot | Out-Null

# 复制一份干净的演示数据到独立目录。
$dataSource = Join-Path $root "data"
$dataDir = Join-Path $demoRoot "data"
Copy-Item -Recurse -Force $dataSource $dataDir

# 删除学生甲、乙、丙第一学期高等数学的成绩记录，制造 3 个"未录入"。
$scoresPath = Join-Path $dataDir "scores.txt"
$lines = [System.IO.File]::ReadAllLines($scoresPath)
$kept = @()
foreach ($line in $lines) {
    if ($line -match '^2026000[123]\tE_T1\tS_MATH\t') { continue }
    $kept += $line
}
$utf8Bom = New-Object System.Text.UTF8Encoding($true)
[System.IO.File]::WriteAllLines($scoresPath, $kept, $utf8Bom)

$dataArg = "build/entry-demo/data"
$reportArg = "build/entry-demo/reports"
$exportArg = "build/entry-demo/exports"
$logArg = "build/entry-demo/logs"

$inputLines = @(
    # 主菜单登录
    "1", "t001", "123456",

    # 教师菜单 1：成绩录入与修改
    "1",
    # 班级：软件2601
    "1",
    # 课程：高等数学（学期由课程自动确定）
    "1",

    # 连续录入：学生甲、乙、丙（名单序号 1、2、3）
    "1", "81",
    "2", "77",
    "3", "96",

    # 0 结束录入，再退出教师登录和系统
    "0",
    "0",
    "0"
)

$outputFile = Join-Path $root "docs\连续录入演示输出.txt"
$inputLines -join "`n" |
    & $exe --data-dir $dataArg --report-dir $reportArg `
        --export-dir $exportArg --log-dir $logArg |
    Tee-Object -FilePath $outputFile

if ($LASTEXITCODE -ne 0) {
    Write-Error "连续录入演示失败，退出码 $LASTEXITCODE"
    exit $LASTEXITCODE
}

$outputText = [System.IO.File]::ReadAllText($outputFile)
$outputText = [regex]::Replace(
    $outputText, '[ \t]+(?=\r?$)', '',
    [System.Text.RegularExpressions.RegexOptions]::Multiline
)
[System.IO.File]::WriteAllText($outputFile, $outputText, $utf8Bom)

Write-Host ""
Write-Host "连续录入演示输出已保存: $outputFile"
