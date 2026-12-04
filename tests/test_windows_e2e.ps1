<#
.SYNOPSIS
    Safe, isolated Windows 10/11 end-to-end verification script for Windhawk Control Panel Restorer.
    Tests unit tests + mock windhawk-cli.exe contract WITHOUT touching any real Windhawk install or registry keys.
.PARAMETER BinDir
    Directory containing WindhawkControlPanelRestorer.exe, mock-windhawk-cli.exe, and tests_unit.exe.
.PARAMETER ProbeRealWindhawk
    Optional switch: runs a strictly READ-ONLY check against an installed windhawk-cli.exe (`--version` and `--json mod list`).
#>
param(
    [string]$BinDir = ".\build-msvc\Release",
    [switch]$ProbeRealWindhawk
)

$ErrorActionPreference = "Stop"

$unitExe = Join-Path $BinDir "tests_unit.exe"
$mockExe = Join-Path $BinDir "mock-windhawk-cli.exe"
$appExe  = Join-Path $BinDir "WindhawkControlPanelRestorer.exe"

foreach ($f in @($unitExe, $mockExe, $appExe)) {
    if (-not (Test-Path $f)) { throw "Missing required binary: $f" }
}

Write-Host "==> 1. Running native Windows unit tests..." -ForegroundColor Cyan
& $unitExe
if ($LASTEXITCODE -ne 0) { throw "tests_unit.exe failed with exit code $LASTEXITCODE" }

Write-Host "==> 2. Creating isolated portable mock Windhawk directory..." -ForegroundColor Cyan
$tmpRoot = Join-Path $env:TEMP ("WcprTest_" + [Guid]::NewGuid().ToString("N").Substring(0, 8))
New-Item -ItemType Directory -Path $tmpRoot | Out-Null
try {
    Copy-Item $mockExe (Join-Path $tmpRoot "windhawk-cli.exe")
    Set-Content -Path (Join-Path $tmpRoot "windhawk.ini") -Value "[Storage]`r`nPortable=1`r`nAppDataPath=Data`r`n" -Encoding Unicode
    $cli = Join-Path $tmpRoot "windhawk-cli.exe"

    $ver = (& $cli --version).Trim()
    if ($ver -notmatch "2\.0\.0-beta\.1 \(mock\)") { throw "Unexpected --version output: $ver" }
    Write-Host "    --version OK: $ver"

    $instJson = & $cli --json --app-root $tmpRoot mod install control-panel-revival --disabled | ConvertFrom-Json
    if (-not $instJson.success -or $instJson.data.enabled -ne $false) { throw "mod install --disabled failed" }

    $enJson = & $cli --json --app-root $tmpRoot mod enable control-panel-revival | ConvertFrom-Json
    if (-not $enJson.success -or $enJson.data.enabled -ne $true) { throw "mod enable failed" }

    & $cli --json --app-root $tmpRoot mod remove control-panel-revival | Out-Null
    if ($LASTEXITCODE -ne 2) { throw "Expected exit code 2 without --yes, got $LASTEXITCODE" }

    $bk = Join-Path $tmpRoot "backup.json"
    $bkJson = & $cli --json --app-root $tmpRoot data export --out $bk | ConvertFrom-Json
    if (-not $bkJson.success -or -not (Test-Path $bk)) { throw "data export failed" }

    $rmJson = & $cli --json --app-root $tmpRoot --yes mod remove control-panel-revival | ConvertFrom-Json
    if (-not $rmJson.success -or -not $rmJson.data.removed) { throw "mod remove --yes failed" }

    $env:MOCK_WINDHAWK_ERROR = "access_denied"
    $uacRaw = & $cli --json --app-root $tmpRoot mod install control-panel-revival
    $uacCode = $LASTEXITCODE
    Remove-Item Env:MOCK_WINDHAWK_ERROR
    $uacObj = $uacRaw | ConvertFrom-Json
    if ($uacCode -ne 12 -or $uacObj.error.details.osError -ne 5) {
        throw "Expected exit 12 + osError=5, got $uacCode"
    }
    Write-Host "    All mock CLI contract tests passed!" -ForegroundColor Green

    Write-Host "==> 3. Smoke-launching WindhawkControlPanelRestorer.exe against mock folder..." -ForegroundColor Cyan
    $proc = Start-Process -FilePath $appExe -ArgumentList @("--lang", "it", "--windhawk-dir", $tmpRoot) -PassThru
    Start-Sleep -Seconds 3
    if ($proc.HasExited) { throw "GUI exited prematurely with code $($proc.ExitCode)" }
    $proc.CloseMainWindow() | Out-Null
    if (-not $proc.WaitForExit(5000)) { $proc.Kill() }
    Write-Host "    GUI smoke launch & clean exit OK!" -ForegroundColor Green
} finally {
    Remove-Item -Recurse -Force $tmpRoot -ErrorAction SilentlyContinue
}

if ($ProbeRealWindhawk) {
    Write-Host "==> 4. Optional READ-ONLY probe of real Windhawk 2.0 installation..." -ForegroundColor Cyan
    $realCli = "C:\Program Files\Windhawk\windhawk-cli.exe"
    if (Test-Path $realCli) {
        & $realCli --version
        $listRaw = & $realCli --json mod list
        Write-Host "    exit=$LASTEXITCODE, payload length=$($listRaw.Length) chars"
    } else {
        Write-Host "    Not installed at $realCli (skipped)." -ForegroundColor Yellow
    }
}

Write-Host "==> Windows E2E verification PASSED." -ForegroundColor Green
