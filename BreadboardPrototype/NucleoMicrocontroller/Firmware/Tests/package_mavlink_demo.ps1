param(
    [string]$PackageName = 'ECE480-MAVLink-demo-2026-11-08',
    [string]$CmakePath = 'cmake',
    [string]$ObjcopyPath = 'arm-none-eabi-objcopy',
    [switch]$SkipBuild,
    [switch]$Force
)
$ErrorActionPreference = 'Stop'
if ($PackageName -notmatch '^[A-Za-z0-9._-]+$') { throw 'Use a plain filename for PackageName.' }
$firmwareRoot = Split-Path -Parent $PSScriptRoot
$buildRoot = Join-Path $firmwareRoot 'build'
New-Item -ItemType Directory -Path $buildRoot -Force | Out-Null
$zipPath = Join-Path $buildRoot ($PackageName + '.zip')
if ((Test-Path -LiteralPath $zipPath) -and -not $Force) {
    throw 'Package already exists. Choose another PackageName or explicitly use -Force.'
}
if (-not $SkipBuild) {
    Push-Location -LiteralPath $firmwareRoot
    try {
        & $CmakePath --preset MavlinkRelease
        if ($LASTEXITCODE -ne 0) { throw 'MAVLink configure failed.' }
        & $CmakePath --build --preset MavlinkRelease
        if ($LASTEXITCODE -ne 0) { throw 'MAVLink build failed.' }
    } finally { Pop-Location }
}
$image = Join-Path $buildRoot 'MavRel/ECE_480_Optical_Flow_Prototype.elf'
$map = Join-Path $buildRoot 'MavRel/ECE_480_Optical_Flow_Prototype.map'
$cache = Join-Path $buildRoot 'MavRel/CMakeCache.txt'
if (-not (Test-Path -LiteralPath $image) -or -not (Test-Path -LiteralPath $map)) {
    throw 'Build MavlinkRelease before packaging.'
}
if (-not (Select-String -LiteralPath $cache -Pattern '^TELEMETRY_MAVLINK:BOOL=ON$' -Quiet)) {
    throw 'The selected image is not configured for MAVLink.'
}
# Short staging paths avoid Windows archive/object path limits. A new directory
# is used for every run; no recursive cleanup or unrelated directory deletion.
$stage = Join-Path ([IO.Path]::GetTempPath()) ('ece480mav-' + [Guid]::NewGuid().ToString('N').Substring(0, 8))
$payload = Join-Path $stage 'MAVLinkDemo'
$sourceTarget = Join-Path $payload 'Firmware'
$prebuilt = Join-Path $payload 'Prebuilt'
New-Item -ItemType Directory -Path $sourceTarget, $prebuilt -Force | Out-Null

function Copy-SourceTree([string]$Source, [string]$Destination) {
    foreach ($entry in (Get-ChildItem -LiteralPath $Source -Force)) {
        if (($entry.Attributes -band [IO.FileAttributes]::ReparsePoint) -ne 0) {
            throw ('Refusing an external/reparse-point source: ' + $entry.FullName)
        }
        if ($entry.PSIsContainer) {
            if ($entry.Name -in @('build', '.git', '.vscode', '.settings', '__pycache__')) { continue }
            $target = Join-Path $Destination $entry.Name
            New-Item -ItemType Directory -Path $target -Force | Out-Null
            Copy-SourceTree $entry.FullName $target
        } else {
            if ($entry.Name -in @('.clangd', '.mxproject') -or $entry.Name -match '\.(bak|code-workspace|pyc)$') { continue }
            Copy-Item -LiteralPath $entry.FullName -Destination (Join-Path $Destination $entry.Name)
        }
    }
}
Copy-SourceTree $firmwareRoot $sourceTarget
Copy-Item -LiteralPath (Join-Path $PSScriptRoot 'Package/README.md') -Destination (Join-Path $payload 'README.md')
Copy-Item -LiteralPath (Join-Path $PSScriptRoot 'Package/MESSAGE_CONTRACT.json') -Destination (Join-Path $payload 'MESSAGE_CONTRACT.json')
Copy-Item -LiteralPath $image -Destination (Join-Path $prebuilt 'firmware.elf')
Copy-Item -LiteralPath $map -Destination (Join-Path $prebuilt 'firmware.map')
& $ObjcopyPath -O binary $image (Join-Path $prebuilt 'firmware.bin')
if ($LASTEXITCODE -ne 0) { throw 'Firmware binary export failed.' }

$files = @(Get-ChildItem -LiteralPath $payload -Recurse -File | Sort-Object FullName | ForEach-Object {
    [ordered]@{path=$_.FullName.Substring($payload.Length + 1).Replace('\', '/');
               bytes=$_.Length; sha256=(Get-FileHash -LiteralPath $_.FullName -Algorithm SHA256).Hash.ToLowerInvariant()}
})
$head = & git -C $firmwareRoot rev-parse HEAD
if ($LASTEXITCODE -ne 0) { $head = 'unavailable' }
$verifiedHash = '42e828166cdfdbe78044f1623ca1698fd00da7bc053eb2cf5f0ab9cdb5041a67'
$includedHash = (Get-FileHash -LiteralPath $image -Algorithm SHA256).Hash.ToLowerInvariant()
$sourcePathspec = @('.', ':(exclude)build', ':(exclude).vscode', ':(exclude).settings',
    ':(exclude).clangd', ':(exclude).mxproject', ':(glob,exclude)**/__pycache__/**',
    ':(glob,exclude)**/*.code-workspace', ':(glob,exclude)**/*.bak', ':(glob,exclude)**/*.pyc')
$dirtySource = @(& git -C $firmwareRoot status --porcelain -- @sourcePathspec)
$manifest = [ordered]@{
    package=$PackageName; generated_utc=[DateTime]::UtcNow.ToString('o');
    source_base_commit=([string]$head).Trim(); source_includes_uncommitted_changes=($dirtySource.Count -gt 0);
    target='NUCLEO-F103RB'; preset='MavlinkRelease'; raw_binary_address='0x08000000';
    verified_image_sha256=$verifiedHash; included_image_sha256=$includedHash;
    included_image_matches_verified=($includedHash -eq $verifiedHash);
    recorded_verification=@{date='2026-11-08';software_checks_passed=56;applies_to_image_sha256=$verifiedHash;
        physical_validation='Connection verified; precise distance and rotation validation pending'};
    hash_scope='All files except MANIFEST.json itself'; files=$files
}
$manifest | ConvertTo-Json -Depth 7 | Set-Content -LiteralPath (Join-Path $payload 'MANIFEST.json') -Encoding UTF8
Add-Type -AssemblyName System.IO.Compression
Add-Type -AssemblyName System.IO.Compression.FileSystem
if (Test-Path -LiteralPath $zipPath) { Remove-Item -LiteralPath $zipPath -Force }
# .NET Framework's directory helper can put Windows backslashes into ZIP entry
# names. Write canonical forward-slash names for portable extraction instead.
$archive = [IO.Compression.ZipFile]::Open($zipPath, [IO.Compression.ZipArchiveMode]::Create)
try {
    foreach ($item in (Get-ChildItem -LiteralPath $payload -Recurse -File)) {
        $relative = $item.FullName.Substring($payload.Length + 1).Replace('\', '/')
        [void][IO.Compression.ZipFileExtensions]::CreateEntryFromFile(
            $archive, $item.FullName, ('MAVLinkDemo/' + $relative), [IO.Compression.CompressionLevel]::Optimal)
    }
} finally { $archive.Dispose() }
# Verify every archive payload hash, not merely that a ZIP file was produced.
$zip = [IO.Compression.ZipFile]::OpenRead($zipPath)
try {
    if ($zip.Entries.Count -ne $files.Count + 1 -or $null -eq $zip.GetEntry('MAVLinkDemo/MANIFEST.json')) {
        throw 'Unexpected archive contents or missing manifest.'
    }
    foreach ($file in $files) {
        $entry = $zip.GetEntry('MAVLinkDemo/' + $file.path)
        if ($null -eq $entry -or $entry.Length -ne $file.bytes) { throw ('Missing/wrong archive entry: ' + $file.path) }
        $stream = $entry.Open()
        $sha = [Security.Cryptography.SHA256]::Create()
        try { $actual = ([BitConverter]::ToString($sha.ComputeHash($stream))).Replace('-', '').ToLowerInvariant() }
        finally { $stream.Dispose(); $sha.Dispose() }
        if ($actual -ne $file.sha256) { throw ('Archive checksum mismatch: ' + $file.path) }
    }
} finally { $zip.Dispose() }
Write-Output ('Package: ' + $zipPath)
Write-Output ('Verified payload files: ' + $files.Count)
Get-FileHash -LiteralPath $zipPath -Algorithm SHA256
