param([string]$File = 'samples/demo.wav')
$ErrorActionPreference = 'Stop'
Set-Location $PSScriptRoot
$executable = Join-Path $PSScriptRoot 'build/msvc/WaveForge_artefacts/Release/WaveForge.exe'
if (-not (Test-Path -LiteralPath $executable)) { & "$PSScriptRoot\build.ps1" }
if (Test-Path -LiteralPath $File) { & $executable (Resolve-Path -LiteralPath $File).Path }
else { & $executable }
