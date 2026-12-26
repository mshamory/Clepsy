# Write the winget manifest for a release, to submit to microsoft/winget-pkgs.
#
#   .\scripts\winget-manifest.ps1 -Version 1.2.3 -License <SPDX id>
#       -> build\dist\winget\manifests\m\mshamory\Clepsy\1.2.3\*.yaml
#
# The hash must be that of the installer users download, so run it on the installer from the
# GitHub release: the release workflow does this. A local build has a different hash.
param(
    [Parameter(Mandatory)] [ValidatePattern('^\d+\.\d+\.\d+$')] [string] $Version,
    [string] $Installer, # default: build\dist\Clepsy-<version>-x64-setup.exe
    [string] $License    # winget requires one, and the repository doesn't have a license yet
)
$ErrorActionPreference = 'Stop'
$root = Split-Path $PSScriptRoot -Parent
$id = 'mshamory.Clepsy'
$repo = 'https://github.com/mshamory/clepsy'
$schema = '1.10.0'

if (-not $Installer) { $Installer = Join-Path $root "build\dist\Clepsy-$Version-x64-setup.exe" }
if (-not (Test-Path $Installer)) { throw "Installer not found: $Installer" }
$hash = (Get-FileHash $Installer -Algorithm SHA256).Hash

if (-not $License) {
    $License = 'TODO-CHOOSE-A-LICENSE'
    Write-Warning "No -License given: the manifest says '$License'. Don't submit it to winget like that."
}

$out = Join-Path $root "build\dist\winget\manifests\m\mshamory\Clepsy\$Version"
Remove-Item $out -Recurse -Force -ErrorAction SilentlyContinue
New-Item -ItemType Directory -Force $out | Out-Null

function Write-Manifest([string] $suffix, [string] $type, [string] $body) {
    $text = "# yaml-language-server: `$schema=https://aka.ms/winget-manifest.$type.$schema.schema.json`n`n" +
        "PackageIdentifier: $id`nPackageVersion: $Version`n" + $body.Trim() +
        "`nManifestType: $type`nManifestVersion: $schema`n"
    # UTF-8 without a byte-order mark, which Set-Content can't write in Windows PowerShell.
    [IO.File]::WriteAllText((Join-Path $out "$id$suffix.yaml"), $text.Replace("`r`n", "`n"))
}

Write-Manifest '' 'version' 'DefaultLocale: en-US'

# ProductCode is the AppId in installer\Clepsy.iss, plus Inno Setup's "_is1".
Write-Manifest '.installer' 'installer' @"
Platform:
- Windows.Desktop
MinimumOSVersion: 10.0.19041.0
InstallerType: inno
Scope: user
InstallModes:
- interactive
- silent
- silentWithProgress
UpgradeBehavior: install
ProductCode: '{5F0A7C1E-93D4-4B6B-8E57-C2D1A6F4B930}_is1'
Installers:
- Architecture: x64
  InstallerUrl: $repo/releases/download/v$Version/Clepsy-$Version-x64-setup.exe
  InstallerSha256: $hash
"@

Write-Manifest '.locale.en-US' 'defaultLocale' @"
PackageLocale: en-US
Publisher: mshamory
PublisherUrl: https://github.com/mshamory
PublisherSupportUrl: $repo/issues
PackageName: Clepsy
PackageUrl: $repo
License: $License
ShortDescription: Alarms, countdowns and stopwatches that work with your media keys.
Moniker: clepsy
Tags:
- alarm
- countdown
- stopwatch
- timer
ReleaseNotesUrl: $repo/releases/tag/v$Version
"@

Write-Host "Wrote the winget manifest to $out"
