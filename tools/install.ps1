#requires -Version 5.1
[CmdletBinding()]
param(
    [Parameter(Mandatory = $true)]
    [string]$GameDir
)

$ErrorActionPreference = 'Stop'
$root = Split-Path -Parent $PSScriptRoot
$source = Join-Path $root 'dist\winhttp.dll'
if (-not (Test-Path -LiteralPath $source)) {
    throw "Build output not found: $source. Run tools\build.ps1 first."
}
if (-not (Test-Path -LiteralPath $GameDir -PathType Container)) {
    throw "Game directory not found: $GameDir"
}
$GameDir = (Resolve-Path -LiteralPath $GameDir).Path

if (-not (Test-Path -LiteralPath (Join-Path $GameDir 'version.dll'))) {
    throw 'MelonLoader must be installed first: version.dll was not found. Use MelonLoader 0.7.2 for this setup.'
}
if (-not (Test-Path -LiteralPath (Join-Path $GameDir 'MelonLoader\net6\MelonLoader.dll'))) {
    throw 'MelonLoader 0.7.2 (net6) was not found in MelonLoader\net6. Install it before this module.'
}
if (Get-Process -Name Phasmophobia -ErrorAction SilentlyContinue) {
    throw 'Phasmophobia is running. Close it before installing the module.'
}

$destination = Join-Path $GameDir 'winhttp.dll'
if (Test-Path -LiteralPath $destination) {
    $oldHash = (Get-FileHash -LiteralPath $destination -Algorithm SHA256).Hash
    $newHash = (Get-FileHash -LiteralPath $source -Algorithm SHA256).Hash
    if ($oldHash -ne $newHash) {
        $backup = Join-Path $GameDir ('winhttp.dll.bak-' + (Get-Date -Format 'yyyyMMdd-HHmmss'))
        Copy-Item -LiteralPath $destination -Destination $backup
        Write-Host "Existing winhttp.dll backed up to $backup"
    }
}

Copy-Item -LiteralPath $source -Destination $destination -Force
$installed = Get-Item -LiteralPath $destination
$installedHash = (Get-FileHash -LiteralPath $destination -Algorithm SHA256).Hash
Write-Host ("Installed module: {0} ({1} bytes)" -f $installed.FullName, $installed.Length)
Write-Host ("SHA256: {0}" -f $installedHash)
Write-Host 'Installation order OK: MelonLoader/version.dll was present, module is now winhttp.dll.'
