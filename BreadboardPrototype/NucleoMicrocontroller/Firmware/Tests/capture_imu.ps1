param(
    [string]$Port = 'COM11',
    [ValidateRange(1, 3600)][int]$Seconds = 30,
    [string]$OutputPath,
    [switch]$Quiet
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
$writer = $null
$capturedCount = 0
$watch = [System.Diagnostics.Stopwatch]::new()
try {
    $serial.Open() # Close Serial Monitor first: only one reader can own a COM port.
    $writer = [System.IO.StreamWriter]::new($absolutePath, $false, [System.Text.UTF8Encoding]::new($false))
    $writer.AutoFlush = $true
    $serial.DiscardInBuffer()
    $watch.Start()
    Write-Host ("Streaming {0} at 115200 baud for {1} seconds. Log: {2}" -f $Port, $Seconds, $absolutePath)
    while ($watch.Elapsed.TotalSeconds -lt $Seconds) {
        try {
            $line = $serial.ReadLine().TrimEnd("`r")
            if ($line.StartsWith('IMU ')) {
                $writer.WriteLine($line)
                ++$capturedCount
                if (-not $Quiet) { Write-Output $line }
            }
        } catch [System.TimeoutException] { }
    }
} finally {
    if ($serial.IsOpen) { $serial.Close() }
    $serial.Dispose()
    if ($null -ne $writer) { $writer.Dispose() }
    $watch.Stop()
}
Write-Output ("Captured {0} lines in {1:N2} seconds: {2}" -f $capturedCount, $watch.Elapsed.TotalSeconds, $absolutePath)
if ($capturedCount -eq 0) { throw 'No complete IMU lines received.' }
