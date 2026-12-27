# Build, test and (optionally) package Clepsy. Used locally and by the GitHub workflows.
#
#   .\scripts\build.ps1                                  # Debug build + unit tests
#   .\scripts\build.ps1 -Configuration Release -Run      # Release build, then launch
#   .\scripts\build.ps1 -Configuration Release -Version 1.2.3 -Package
#                                                        # -> build\dist\Clepsy-1.2.3-x64.zip (+ symbols zip)
#                                                        #    and Clepsy-1.2.3-x64-setup.exe (needs Inno Setup 6)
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

# Inno Setup's compiler: on PATH, or where its installer puts it (for all users or just this one).
function Find-InnoSetup {
    $onPath = Get-Command ISCC.exe -ErrorAction SilentlyContinue
    if ($onPath) { return $onPath.Source }
    foreach ($base in ${env:ProgramFiles(x86)}, $env:ProgramFiles, (Join-Path $env:LOCALAPPDATA 'Programs')) {
        $iscc = Join-Path $base 'Inno Setup 6\ISCC.exe'
        if (Test-Path $iscc) { return $iscc }
    }
    throw 'Inno Setup 6 (ISCC.exe) not found; -Package needs it. Install it: winget install --id JRSoftware.InnoSetup --scope user'
}

# Fail before the build, not after it.
if ($Package) { $iscc = Find-InnoSetup }

# Windows keeps a running program's file locked, which would only show when linking.
$out = Join-Path $root "build\app\x64\$Configuration"
if (Get-Process Clepsy -ErrorAction SilentlyContinue | Where-Object Path -eq (Join-Path $out 'Clepsy.exe')) {
    throw "Clepsy is running from $out, so it can't be rebuilt. Quit it from its icon in the notification area (closing its window only hides it), then try again."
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
        $skip = '*.pdb', '*.ilk', '*.exp', '*.lib', 'built-with-packages.config'
        Copy-Item (Join-Path $out '*') $stage -Recurse -Exclude $skip
        Get-ChildItem $stage -Recurse -File -Include $skip | Remove-Item

        # Clepsy's license, and those of the Microsoft libraries in the package: WebView2 (BSD)
        # and C++/WinRT (MIT) require it, and the Windows App SDK has its own terms.
        Copy-Item (Join-Path $root 'LICENSE') (Join-Path $stage 'LICENSE.txt')
        $licenses = New-Item -ItemType Directory -Force (Join-Path $stage 'licenses')
        Copy-Item (Join-Path $root 'installer\MICROSOFT-COMPONENTS.txt') $licenses
        $packages = ([xml](Get-Content (Join-Path $root 'src\app\packages.config'))).packages.package
        foreach ($entry in @('Microsoft.WindowsAppSDK.Base', 'license.txt'), @('Microsoft.WindowsAppSDK.Base', 'NOTICE.txt'), @('Microsoft.WindowsAppSDK.WinUI', 'NOTICE.txt'),
            @('Microsoft.Web.WebView2', 'LICENSE.txt'), @('Microsoft.Web.WebView2', 'NOTICE.txt'), @('Microsoft.Windows.CppWinRT', 'LICENSE')) {
            $id, $file = $entry
            $packageVersion = ($packages | Where-Object id -eq $id).version
            Copy-Item (Join-Path $root "packages\$id.$packageVersion\$file") (Join-Path $licenses "$id.$([IO.Path]::GetFileNameWithoutExtension($file)).txt")
        }

        $zip = "$stage.zip"
        $symbols = Join-Path $dist "Clepsy-$Version-x64-symbols.zip"
        Remove-Item $zip, $symbols -ErrorAction SilentlyContinue
        Compress-Archive -Path (Join-Path $stage '*') -DestinationPath $zip
        Compress-Archive -Path (Join-Path $out '*.pdb') -DestinationPath $symbols

        # The installer, from the same files. Setup keeps the file list to clean up after updates.
        $setup = "$stage-setup.exe"
        $fileList = Join-Path $dist 'installed-files.txt'
        Remove-Item $setup -ErrorAction SilentlyContinue
        Get-ChildItem $stage -Recurse -File | ForEach-Object { $_.FullName.Substring($stage.Length + 1) } |
            Set-Content $fileList -Encoding UTF8
        Invoke-Checked $iscc @('/Qp', "/DAppVersion=$Version", "/DStageDir=$stage", "/DFileList=$fileList",
            "/DOutputDir=$dist", (Join-Path $root 'installer\Clepsy.iss'))

        Remove-Item $stage -Recurse -Force
        Remove-Item $fileList
        Write-Host "Packaged $setup"
        Write-Host "Packaged $zip"
        Write-Host "Packaged $symbols"
    }

    if ($Run) { Start-Process (Join-Path $out 'Clepsy.exe') }
} finally {
    Pop-Location
}
