$ErrorActionPreference = 'Stop'
$firmwareRoot = Split-Path -Parent $PSScriptRoot
$environmentDir = Join-Path $firmwareRoot 'build/mavlink-venv'
$python = Join-Path $environmentDir 'Scripts/python.exe'
if (-not (Test-Path -LiteralPath $python)) {
    & py -3 -m venv $environmentDir
    if ($LASTEXITCODE -ne 0) { throw 'Install Python 3 and its py launcher, then rerun this setup.' }
}
& $python -m pip install -r (Join-Path $PSScriptRoot 'requirements-mavlink.txt')
if ($LASTEXITCODE -ne 0) { throw 'Unable to install the pymavlink receiver dependencies.' }
Write-Output 'MAVLink receiver ready. Run Tests/capture_mavlink.ps1 -Port COM11 -DisplayHz 2.'
