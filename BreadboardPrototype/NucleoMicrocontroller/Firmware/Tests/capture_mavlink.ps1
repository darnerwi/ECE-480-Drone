param(
    [string]$Port = 'COM11',
    [ValidateRange(0, 86400)][int]$Seconds = 30,
    [ValidateRange(1, 20)][int]$DisplayHz = 2,
    [Nullable[double]]$ExpectedDistanceM,
    [ValidateRange(0, 30)][double]$DistanceToleranceM = 0.05,
    [ValidateSet('x', 'y')][string]$RotationAxis,
    [ValidateRange(1, 255)][int]$MinFlowQuality = 1,
    [string]$OutputPath
)
$ErrorActionPreference = 'Stop'
$firmwareRoot = Split-Path -Parent $PSScriptRoot
$python = Join-Path $firmwareRoot 'build/mavlink-venv/Scripts/python.exe'
if (-not (Test-Path -LiteralPath $python)) {
    throw 'Run Tests/setup_mavlink.ps1 once to install the local pymavlink receiver environment.'
}
$arguments = @((Join-Path $PSScriptRoot 'capture_mavlink.py'), '--port', $Port,
               '--seconds', [string]$Seconds, '--display-hz', [string]$DisplayHz,
               '--min-flow-quality', [string]$MinFlowQuality)
if ($null -ne $ExpectedDistanceM) {
    $arguments += @('--expected-distance-m', ([double]$ExpectedDistanceM).ToString([Globalization.CultureInfo]::InvariantCulture),
                    '--distance-tolerance-m', $DistanceToleranceM.ToString([Globalization.CultureInfo]::InvariantCulture))
}
if ($RotationAxis) { $arguments += @('--rotation-axis', $RotationAxis) }
if ($OutputPath) { $arguments += @('--output', $OutputPath) }
& $python -u @arguments
if ($LASTEXITCODE -ne 0) { throw ('MAVLink receiver exited with code ' + $LASTEXITCODE) }
