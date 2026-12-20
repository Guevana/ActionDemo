[CmdletBinding()]
param(
    [ValidateSet("Fast", "Network", "Full")]
    [string]$Mode = "Fast",

    [string]$EngineRoot = "E:\UE_5.8",

    [string]$PythonExe = "python",

    [switch]$RealRHI
)

$ErrorActionPreference = "Stop"
if ($RealRHI -and $Mode -ne "Full") {
    throw "-RealRHI requires -Mode Full."
}
$repoRoot = (Resolve-Path (Join-Path $PSScriptRoot "..\..")).Path
$localPython = Join-Path $repoRoot ".venv-docs\Scripts\python.exe"
if ($PythonExe -eq "python" -and (Test-Path -LiteralPath $localPython)) {
    $PythonExe = $localPython
}

function Invoke-Checked {
    param(
        [Parameter(Mandatory = $true)][string]$Label,
        [Parameter(Mandatory = $true)][scriptblock]$Command
    )

    Write-Host "== $Label ==" -ForegroundColor Cyan
    & $Command
    if ($LASTEXITCODE -ne 0) {
        throw "$Label failed with exit code $LASTEXITCODE."
    }
}

Push-Location $repoRoot
try {
    & $PythonExe -c "import yaml, mkdocs"
    if ($LASTEXITCODE -ne 0) {
        throw "Python documentation dependencies are missing. Run: python -m pip install -r Tools/Docs/requirements.lock"
    }

    Invoke-Checked "Documentation verifier regression tests" {
        & $PythonExe -m unittest discover -s Tools/Docs -p "test_*.py"
    }

    Invoke-Checked "Documentation contracts and repository facts" {
        & $PythonExe "Tools\Docs\verify_docs.py" --group all
    }

    Invoke-Checked "MkDocs strict build" {
        & $PythonExe -m mkdocs build --strict --clean
    }

    if (-not (Test-Path -LiteralPath (Join-Path $repoRoot "node_modules\.bin\markdownlint-cli2.cmd"))) {
        throw "markdownlint-cli2 is missing. Run npm ci from the repository root."
    }
    $markdownLint = Join-Path $repoRoot "node_modules\.bin\markdownlint-cli2.cmd"
    Invoke-Checked "Markdown formatting" {
        & $markdownLint
    }

    if ($Mode -eq "Network") {
        if (-not (Get-Command lychee -ErrorAction SilentlyContinue)) {
            throw "Network mode requires Lychee. Install it or use offline Fast mode."
        }
        Invoke-Checked "External links" {
            & lychee --config lychee.toml README.md AGENTS.md CLAUDE.md docs
        }
    }

    if ($Mode -eq "Full") {
        $buildBat = Join-Path $EngineRoot "Engine\Build\BatchFiles\Build.bat"
        $editorCmd = Join-Path $EngineRoot "Engine\Binaries\Win64\UnrealEditor-Cmd.exe"
        $uproject = Join-Path $repoRoot "ActionDemo.uproject"
        foreach ($required in @($buildBat, $editorCmd, $uproject)) {
            if (-not (Test-Path -LiteralPath $required)) {
                throw "Full mode requires file: $required"
            }
        }

        Invoke-Checked "ActionDemoEditor build" {
            & $buildBat ActionDemoEditor Win64 Development $uproject -WaitMutex
        }

        # Keep every verification process read-only with respect to local editor configuration.
        $editorArgs = @(
            "-Unattended", "-NoP4", "-NoSplash", "-NoLogTimes", "-DisablePlugins=ModelContextProtocol",
            "-NoWrite", "-SCCProvider=None"
        )
        $commandletArgs = $editorArgs + @("-ProjectOnly", "-NullRHI")
        $compileLog = Join-Path $repoRoot "Saved\Logs\DocsFull-CompileAllBlueprints.log"
        Invoke-Checked "CompileAllBlueprints" {
            & $editorCmd $uproject -run=CompileAllBlueprints @commandletArgs -NoSound "-abslog=$compileLog"
        }
        Invoke-Checked "CompileAllBlueprints log" {
            & $PythonExe "Tools\Docs\verify_docs.py" --group blueprints --blueprint-log $compileLog
        }

        $automationArgs = $editorArgs + @(
            "-culture=en", "-EditorLayoutINI=$(Join-Path $repoRoot 'Saved\Config\ActionDemoAutomationLayout.ini')",
            "-ExecCmds=Automation RunTests ActionDemo; Quit", "-TestExit=Automation Test Queue Empty"
        )
        $automationLog = Join-Path $repoRoot "Saved\Logs\DocsFull-Automation.log"
        Invoke-Checked "Automation RunTests ActionDemo (NullRHI)" {
            & $editorCmd $uproject @automationArgs -NullRHI "-abslog=$automationLog"
        }
        Invoke-Checked "Automation coverage (NullRHI)" {
            & $PythonExe "Tools\Docs\verify_docs.py" --group automation --automation-log $automationLog
        }

        if ($RealRHI) {
            $rhiLog = Join-Path $repoRoot "Saved\Logs\DocsFull-RealRHI.log"
            Invoke-Checked "Automation RunTests ActionDemo (real RHI)" {
                & $editorCmd $uproject @automationArgs -RenderOffscreen -Windowed -ResX=1280 -ResY=720 -NoVSync -NoSound "-abslog=$rhiLog"
            }
            Invoke-Checked "Automation coverage (real RHI)" {
                & $PythonExe "Tools\Docs\verify_docs.py" --group automation --automation-log $rhiLog --real-rhi
            }
        }

        $validationLog = Join-Path $repoRoot "Saved\Logs\DocsFull-DataValidation.log"
        Invoke-Checked "DataValidation" {
            & $editorCmd $uproject -run=DataValidation @commandletArgs "-abslog=$validationLog"
        }
        Invoke-Checked "DataValidation warning contract" {
            & $PythonExe "Tools\Docs\verify_docs.py" --group data-validation --data-validation-log $validationLog
        }
    }

    Write-Host "Documentation verification completed: Mode=$Mode" -ForegroundColor Green
}
finally {
    Pop-Location
}
