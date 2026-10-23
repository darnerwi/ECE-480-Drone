param(
    [string]$Port = 'COM11',
    [ValidateRange(1, 3600)][int]$Seconds = 30,
    [string]$OutputPath
)
$ErrorActionPreference = 'Stop'
if (-not $OutputPath) {
    $OutputPath = Join-Path (Split-Path -Parent $PSScriptRoot) ('build/hardware-tests/imu-' + (Get-Date -Format 'yyyyMMdd-HHmmss') + '.log')
}
$absolutePath = [System.IO.Path]::GetFullPath($OutputPath)
New-Item -ItemType Directory -Force -Path (Split-Path -Parent $absolutePath) | Out-Null
$serial = [System.IO.Ports.SerialPort]::new($Port, 115200, [System.IO.Ports.Parity]::None, 8, [System.IO.Ports.StopBits]::One)
$serial.ReadTimeout = 250
$serial.Handshake = [System.IO.Ports.Handshake]::None
$serial.DtrEnable = $false
$serial.RtsEnable = $false
$lines = [System.Collections.Generic.List[string]]::new()
try {
    $serial.Open() # Close Serial Monitor first: only one reader can own a COM port.
    $serial.DiscardInBuffer()
    $watch = [System.Diagnostics.Stopwatch]::StartNew()
    while ($watch.Elapsed.TotalSeconds -lt $Seconds) {
        try {
            $line = $serial.ReadLine().TrimEnd("`r")
            if ($line.StartsWith('IMU ')) { $lines.Add($line) }
        } catch [System.TimeoutException] { }
    }
} finally {
    if ($serial.IsOpen) { $serial.Close() }
    $serial.Dispose()
    [System.IO.File]::WriteAllLines($absolutePath, $lines, [System.Text.UTF8Encoding]::new($false))
}
Write-Output ("Captured {0} lines in {1:N2} seconds: {2}" -f $lines.Count, $watch.Elapsed.TotalSeconds, $absolutePath)
if ($lines.Count -eq 0) { throw 'No complete IMU lines received.' }
