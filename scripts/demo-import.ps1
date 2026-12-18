# ============================================================
#  demo-import.ps1
#  批量导入演示：使用 build/import-demo/ 的独立数据，
#  先把软件2601 第一学期高等数学的学生甲、乙、丙设为未录入，
#  再按课程导入 docs/samples/批量导入示例.txt（软件2601 高等数学的 3 名新录入），
#  最后查看软件2601 高等数学统计。输出保存到 docs/批量导入演示输出.txt。
#  不会修改仓库 data/ 中的正式演示数据。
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

$demoRoot = Join-Path $root "build\import-demo"
if (Test-Path $demoRoot) {
    Remove-Item -Recurse -Force $demoRoot
}
New-Item -ItemType Directory -Path $demoRoot | Out-Null

$dataSource = Join-Path $root "data"
$dataDir = Join-Path $demoRoot "data"
Copy-Item -Recurse -Force $dataSource $dataDir

# 制造 3 名"未录入"：删除学生甲、乙、丙第一学期高等数学成绩。
$scoresPath = Join-Path $dataDir "scores.txt"
$lines = [System.IO.File]::ReadAllLines($scoresPath)
$kept = @()
foreach ($line in $lines) {
    if ($line -match '^2026000[123]\tE_T1\tS_MATH\t') { continue }
    $kept += $line
}
$utf8Bom = New-Object System.Text.UTF8Encoding($true)
[System.IO.File]::WriteAllLines($scoresPath, $kept, $utf8Bom)

# 复制示例文件到 ASCII 路径，避免命令行交互中的中文路径问题。
$sampleFile = Join-Path $root "docs\samples\批量导入示例.txt"
$importFile = Join-Path $demoRoot "import.txt"
Copy-Item -Force $sampleFile $importFile

$dataArg = "build/import-demo/data"
$reportArg = "build/import-demo/reports"
$exportArg = "build/import-demo/exports"
$logArg = "build/import-demo/logs"

$inputLines = @(
    # 主菜单登录
    "1", "t001", "123456",

    # 教师菜单 3：按课程批量导入成绩
    "3",
    # 班级：软件2601
    "1",
    # 课程：高等数学（学期自动确定）
    "1",
    # 子菜单 2：导入填好的成绩文件
    "2",
    # 导入文件路径（相对于仓库根目录）
    "build/import-demo/import.txt",
    # 预检后确认导入
    "1",
    # 导入完成后返回教师菜单
    "0",

    # 导入后查看软件2601 高等数学统计，确认成绩已写入
    "5",
    "1",
    "1",

    # 退出教师登录与系统
    "0",
    "0"
)

$outputFile = Join-Path $root "docs\批量导入演示输出.txt"
$inputLines -join "`n" |
    & $exe --data-dir $dataArg --report-dir $reportArg `
        --export-dir $exportArg --log-dir $logArg |
    Tee-Object -FilePath $outputFile

if ($LASTEXITCODE -ne 0) {
    Write-Error "批量导入演示失败，退出码 $LASTEXITCODE"
    exit $LASTEXITCODE
}

$outputText = [System.IO.File]::ReadAllText($outputFile)
$outputText = [regex]::Replace(
    $outputText, '[ \t]+(?=\r?$)', '',
    [System.Text.RegularExpressions.RegexOptions]::Multiline
)
[System.IO.File]::WriteAllText($outputFile, $outputText, $utf8Bom)

Write-Host ""
Write-Host "批量导入演示输出已保存: $outputFile"
