$ErrorActionPreference = 'Stop'
$firmwareRoot = Split-Path -Parent $PSScriptRoot
$vswhere = Join-Path ${env:ProgramFiles(x86)} 'Microsoft Visual Studio/Installer/vswhere.exe'
if (-not (Test-Path -LiteralPath $vswhere)) { throw 'Visual Studio C++ build tools are required.' }
$installation = & $vswhere -latest -products '*' -requires Microsoft.VisualStudio.Component.VC.Tools.x86.x64 -property installationPath
if ($LASTEXITCODE -ne 0 -or -not $installation) { throw 'Visual Studio C++ build tools were not found.' }
$devCommand = Join-Path $installation 'Common7/Tools/VsDevCmd.bat'
$outputDir = Join-Path $firmwareRoot 'build/mavlink-host-tests'
New-Item -ItemType Directory -Path $outputDir -Force | Out-Null
$includes = Join-Path $firmwareRoot 'App/Inc'
$source = Join-Path $firmwareRoot 'App/Src/MavlinkTelemetry.cpp'
$tests = Join-Path $PSScriptRoot 'MavlinkTelemetryTests.cpp'
$command = 'call "' + $devCommand + '" -no_logo -arch=x64 && cl.exe /nologo /std:c++17 /W4 /WX /EHsc /I"' + $includes + '" "' + $source + '" "' + $tests + '" /Fe:MavlinkTelemetryTests.exe /link /INCREMENTAL:NO && MavlinkTelemetryTests.exe'
Push-Location -LiteralPath $outputDir
try {
    & $env:ComSpec /d /s /c $command
    if ($LASTEXITCODE -ne 0) { throw 'MAVLink telemetry tests failed.' }
} finally { Pop-Location }

$appOutputDir = Join-Path $firmwareRoot 'build/app-mavlink-host-tests'
New-Item -ItemType Directory -Path $appOutputDir -Force | Out-Null
$fakeIncludes = Join-Path $PSScriptRoot 'Fakes'
$appSources = @(
    (Join-Path $firmwareRoot 'App/Src/App.cpp'),
    (Join-Path $firmwareRoot 'App/Src/MavlinkTelemetry.cpp'),
    (Join-Path $firmwareRoot 'App/Src/Mpu6050.cpp'),
    (Join-Path $firmwareRoot 'App/Src/Paw3902.cpp'),
    (Join-Path $PSScriptRoot 'FakeImuBus.cpp'),
    (Join-Path $PSScriptRoot 'FakeFlowBus.cpp'),
    (Join-Path $PSScriptRoot 'FakeAfbrS50.cpp'),
    (Join-Path $PSScriptRoot 'AppMavlinkTests.cpp')
)
$quotedSources = ($appSources | ForEach-Object { '"' + $_ + '"' }) -join ' '
$appCommand = 'call "' + $devCommand + '" -no_logo -arch=x64 && cl.exe /nologo /std:c++17 /W4 /WX /EHsc /DTELEMETRY_MAVLINK=1 /I"' + $fakeIncludes + '" /I"' + $includes + '" ' + $quotedSources + ' /Fe:AppMavlinkTests.exe /link /INCREMENTAL:NO && AppMavlinkTests.exe'
Push-Location -LiteralPath $appOutputDir
try {
    & $env:ComSpec /d /s /c $appCommand
    if ($LASTEXITCODE -ne 0) { throw 'MAVLink application integration tests failed.' }
} finally { Pop-Location }
