# Build the native upgrade installer, never run it during packaging.
param([string]$Build = 'build/native/platform/windows/Release')
$ErrorActionPreference = 'Stop'
$root = Split-Path -Parent $PSScriptRoot
$inputDir = (Resolve-Path (Join-Path $root $Build)).Path
$version = (Get-Item (Join-Path $inputDir 'SKey.exe')).VersionInfo.ProductVersion
if ($version -notmatch '^\d+\.\d+\.\d+$') { throw 'Expected a stable version' }
if ((Get-Item (Join-Path $inputDir 'skey_tsf.dll')).VersionInfo.ProductVersion -ne $version) {
    throw 'TSF DLL and companion versions must match'
}
$output = New-Item -Force -ItemType Directory -Path (Join-Path $root 'build/packages')
$target = Join-Path $output.FullName "SKey-$version-Windows-x64.exe"
$compiler = (Get-Command 'makensis.exe' -ErrorAction SilentlyContinue).Source
if (-not $compiler) { $compiler = "${env:ProgramFiles(x86)}\NSIS\makensis.exe" }
# Reject vulnerable NSIS releases (CVE-2025-43715) and unknown version formats.
$nsis = & $compiler /VERSION
if ($LASTEXITCODE -ne 0 -or $nsis -notmatch '^v?(\d+\.\d+(?:\.\d+){0,2})$' -or
    [version]$Matches[1] -lt [version]'3.11') {
    throw "NSIS >= 3.11 required; found '$nsis'"
}
& $compiler '/INPUTCHARSET' 'UTF8' "/DBIN=$inputDir" "/DOUTPUT=$target" "/DVERSION=$version" (Join-Path $PSScriptRoot 'windows.nsi')
if ($LASTEXITCODE -ne 0) { throw 'makensis failed' }
if ((Get-Item $target).VersionInfo.ProductVersion -ne $version) {
    throw 'Installer and companion versions must match'
}
Get-FileHash -Algorithm SHA256 $target
