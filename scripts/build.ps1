# Build, test and (optionally) package Clepsy. Used locally and by the GitHub workflows.
#
#   .\scripts\build.ps1                                  # Debug build + unit tests
#   .\scripts\build.ps1 -Configuration Release -Run      # Release build, then launch
#   .\scripts\build.ps1 -Configuration Release -Version 1.2.3 -Package
#                                                        # -> build\dist\Clepsy-1.2.3-x64.zip (+ symbols zip)
param(
    [ValidateSet('Debug', 'Release')] [string] $Configuration = 'Debug',
    [ValidatePattern('^\d+\.\d+\.\d+$')] [string] $Version,
    [switch] $Package,
    [switch] $SkipTests,
    [switch] $Run
)
$ErrorActionPreference = 'Stop'
$root = Split-Path $PSScriptRoot -Parent
. (Join-Path $PSScriptRoot 'dev-shell.ps1')

function Invoke-Checked([string] $exe, [string[]] $arguments) {
    & $exe @arguments
    if ($LASTEXITCODE) { throw "$exe exited with code $LASTEXITCODE" }
}

Push-Location $root
try {
    $common = @('Clepsy.sln', '-nologo', '-v:minimal', '-p:Platform=x64')
    if ($Version) { $common += "-p:ClepsyVersion=$Version" }

    Invoke-Checked msbuild ($common + @('-t:restore', '-p:RestorePackagesConfig=true'))
    Invoke-Checked msbuild ($common + @('-m', "-p:Configuration=$Configuration"))

    if (-not $SkipTests) {
        Invoke-Checked (Join-Path $root "build\tests\x64\$Configuration\clepsy_core_tests.exe") @()
    }

    $out = Join-Path $root "build\app\x64\$Configuration"
    Write-Host "Built $out\Clepsy.exe"

    if ($Package) {
        if (-not $Version) {
            $Version = (Select-Xml -Path (Join-Path $root 'Directory.Build.props') -XPath '//*[local-name()="ClepsyVersion"]').Node.InnerText
        }
        $dist = Join-Path $root 'build\dist'
        $stage = Join-Path $dist "Clepsy-$Version-x64"
        Remove-Item $stage -Recurse -Force -ErrorAction SilentlyContinue
        New-Item -ItemType Directory -Force $stage | Out-Null

        # The app is unpackaged and self-contained: everything it needs is in the output folder.
        # Leave out linker by-products and debug symbols (those go into a separate zip).
        $skip = '*.pdb', '*.ilk', '*.exp', '*.lib'
        Copy-Item (Join-Path $out '*') $stage -Recurse -Exclude $skip
        Get-ChildItem $stage -Recurse -File -Include $skip | Remove-Item

        $zip = "$stage.zip"
        $symbols = Join-Path $dist "Clepsy-$Version-x64-symbols.zip"
        Remove-Item $zip, $symbols -ErrorAction SilentlyContinue
        Compress-Archive -Path (Join-Path $stage '*') -DestinationPath $zip
        Compress-Archive -Path (Join-Path $out '*.pdb') -DestinationPath $symbols
        Remove-Item $stage -Recurse -Force
        Write-Host "Packaged $zip"
        Write-Host "Packaged $symbols"
    }

    if ($Run) { Start-Process (Join-Path $out 'Clepsy.exe') }
} finally {
    Pop-Location
}
