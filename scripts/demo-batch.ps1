# ============================================================
#  demo-batch.ps1
#  教师端最简批量录入演示：不需要编辑任何文件。
#  先把软件2601 高等数学的学生甲、乙、丙设为未录入，
#  再进入教师菜单 3，按名单顺序直接输入成绩，丁、戊回车跳过。
#  使用 build/batch-demo/ 独立数据，输出保存到 docs/批量录入演示输出.txt。
# ============================================================
$ErrorActionPreference = "Stop"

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

$demoRoot = Join-Path $root "build\batch-demo"
if (Test-Path $demoRoot) {
    Remove-Item -Recurse -Force $demoRoot
}
New-Item -ItemType Directory -Path $demoRoot | Out-Null

$dataSource = Join-Path $root "data"
$dataDir = Join-Path $demoRoot "data"
Copy-Item -Recurse -Force $dataSource $dataDir

# 删除学生甲、乙、丙第一学期高等数学成绩，制造 3 名未录入。
$scoresPath = Join-Path $dataDir "scores.txt"
$lines = [System.IO.File]::ReadAllLines($scoresPath)
$kept = @()
foreach ($line in $lines) {
    if ($line -match '^2026000[123]\tE_T1\tS_MATH\t') { continue }
    $kept += $line
}
$utf8Bom = New-Object System.Text.UTF8Encoding($true)
[System.IO.File]::WriteAllLines($scoresPath, $kept, $utf8Bom)

$dataArg = "build/batch-demo/data"
$reportArg = "build/batch-demo/reports"
$exportArg = "build/batch-demo/exports"
$logArg = "build/batch-demo/logs"

$inputLines = @(
    # 主菜单登录
    "1", "t001", "123456",

    # 教师菜单 3：批量录入本班成绩
    "3",
    # 班级：软件2601
    "1",
    # 课程：高等数学（学期自动确定）
    "1",
    # 子菜单 1：按名单逐个录入
    "1",

    # 按名单顺序输入：甲 81、乙 77、丙 96，丁和戊直接回车跳过
    "81",
    "77",
    "96",
    "",
    "",

    # 退出教师登录与系统
    "0",
    "0"
)

$outputFile = Join-Path $root "docs\批量录入演示输出.txt"
$inputLines -join "`n" |
    & $exe --data-dir $dataArg --report-dir $reportArg `
        --export-dir $exportArg --log-dir $logArg |
    Tee-Object -FilePath $outputFile

if ($LASTEXITCODE -ne 0) {
    Write-Error "批量录入演示失败，退出码 $LASTEXITCODE"
    exit $LASTEXITCODE
}

$outputText = [System.IO.File]::ReadAllText($outputFile)
$outputText = [regex]::Replace(
    $outputText, '[ \t]+(?=\r?$)', '',
    [System.Text.RegularExpressions.RegexOptions]::Multiline
)
[System.IO.File]::WriteAllText($outputFile, $outputText, $utf8Bom)

Write-Host ""
Write-Host "批量录入演示输出已保存: $outputFile"
