[CmdletBinding()]
param(
    [string]$PythonExe = "python"
)

$ErrorActionPreference = "Stop"
$repoRoot = (Resolve-Path (Join-Path $PSScriptRoot "..\..")).Path
$localPython = Join-Path $repoRoot ".venv-docs\Scripts\python.exe"
if ($PythonExe -eq "python" -and (Test-Path -LiteralPath $localPython)) {
    $PythonExe = $localPython
}

& $PythonExe (Join-Path $repoRoot "Tools\Docs\verify_docs.py") --group contracts
if ($LASTEXITCODE -ne 0) {
    throw "文档契约检查失败。"
}
