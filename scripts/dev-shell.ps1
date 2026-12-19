# Loads the MSVC x64 developer environment into the current PowerShell session.
# Dot-source it:   . .\scripts\dev-shell.ps1
$ErrorActionPreference = 'Stop'

if (Get-Command cl.exe -ErrorAction SilentlyContinue) { return }

$vswhere = Join-Path ${env:ProgramFiles(x86)} 'Microsoft Visual Studio\Installer\vswhere.exe'
if (-not (Test-Path $vswhere)) { throw 'vswhere.exe not found. Install VS Build Tools (see README).' }
$env:Path = "$(Split-Path $vswhere);$env:Path" # VsDevCmd shells out to vswhere

$vs = & $vswhere -latest -products * -requires Microsoft.VisualStudio.Component.VC.Tools.x86.x64 -property installationPath
if (-not $vs) { throw 'No Visual Studio install with the C++ x64 toolset found.' }

Import-Module (Join-Path $vs 'Common7\Tools\Microsoft.VisualStudio.DevShell.dll')
Enter-VsDevShell -VsInstallPath $vs -SkipAutomaticLocation -DevCmdArguments '-arch=x64 -host_arch=x64' | Out-Null
Write-Host "MSVC environment loaded from $vs"
