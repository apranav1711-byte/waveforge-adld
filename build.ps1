param([switch]$Run)
$ErrorActionPreference = 'Stop'
Set-Location $PSScriptRoot
$vswhere = "${env:ProgramFiles(x86)}\Microsoft Visual Studio\Installer\vswhere.exe"
$version = & $vswhere -latest -products * -requires Microsoft.VisualStudio.Component.VC.Tools.x86.x64 -property installationVersion
if (-not $version) { throw 'Install Visual Studio C++ Build Tools and a Windows SDK.' }
$major = [int]($version.Split('.')[0])
$generator = if ($major -ge 17) { 'Visual Studio 17 2022' } else { 'Visual Studio 16 2019' }
cmake -S . -B build/msvc -G $generator -A x64
if ($LASTEXITCODE -ne 0) { throw 'CMake configure failed' }
cmake --build build/msvc --config Release --parallel 4
if ($LASTEXITCODE -ne 0) { throw 'Build failed' }
ctest --test-dir build/msvc -C Release --output-on-failure
if ($LASTEXITCODE -ne 0) { throw 'Tests failed' }
if ($Run) { & "$PSScriptRoot\build\msvc\WaveForge_artefacts\Release\WaveForge.exe" }
