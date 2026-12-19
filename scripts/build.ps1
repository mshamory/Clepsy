# Build and test everything.   .\scripts\build.ps1 [-Preset debug|release] [-Run] [-SkipTests]
#   1. CMake: timer engine + unit tests (ctest)
#   2. MSBuild: NuGet restore + the WinUI 3 app (Clepsy.sln)
param(
    [ValidateSet('debug', 'release')] [string] $Preset = 'debug',
    [switch] $Run,
    [switch] $SkipTests
)
$ErrorActionPreference = 'Stop'
$root = Split-Path $PSScriptRoot -Parent
. (Join-Path $PSScriptRoot 'dev-shell.ps1')
$configuration = if ($Preset -eq 'release') { 'Release' } else { 'Debug' }

Push-Location $root
try {
    if (-not $SkipTests) {
        cmake --preset $Preset;        if ($LASTEXITCODE) { exit $LASTEXITCODE }
        cmake --build --preset $Preset; if ($LASTEXITCODE) { exit $LASTEXITCODE }
        ctest --preset $Preset;        if ($LASTEXITCODE) { exit $LASTEXITCODE }
    }

    msbuild Clepsy.sln -nologo -v:minimal -t:restore -p:RestorePackagesConfig=true -p:Platform=x64
    if ($LASTEXITCODE) { exit $LASTEXITCODE }
    msbuild Clepsy.sln -nologo -v:minimal -m -p:Configuration=$configuration -p:Platform=x64
    if ($LASTEXITCODE) { exit $LASTEXITCODE }

    $exe = Join-Path $root "build\app\x64\$configuration\Clepsy.exe"
    Write-Host "Built $exe"
    if ($Run) { Start-Process $exe }
} finally {
    Pop-Location
}
