# ============================================================
#  run.ps1
#  在仓库根目录启动 GradeHub，使用仓库内的 data/ 与 reports/。
# ============================================================
$ErrorActionPreference = "Stop"

$root = Split-Path -Parent $PSScriptRoot
Set-Location $root

& (Join-Path $root "build\gradehub.exe") --data-dir "data" --report-dir "reports" `
    --export-dir "exports" --log-dir "logs"
