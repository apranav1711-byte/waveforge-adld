$ErrorActionPreference = 'Stop'
$project = Split-Path $PSScriptRoot -Parent
Set-Location $project
$bundle = Join-Path $project 'outputs/WaveForge'
New-Item -ItemType Directory -Force "$bundle/samples" | Out-Null
Copy-Item -LiteralPath 'build/msvc/WaveForge_artefacts/Release/WaveForge.exe' -Destination $bundle
Copy-Item -LiteralPath 'samples/demo.wav' -Destination "$bundle/samples"
Copy-Item -LiteralPath 'README.md' -Destination "$bundle/README.md"
Copy-Item -LiteralPath 'build/msvc/_deps/juce-src/LICENSE.md' -Destination "$bundle/JUCE-LICENSE.md"
@'
@echo off
cd /d "%~dp0"
start "WaveForge" "%~dp0WaveForge.exe" "%~dp0samples\demo.wav"
'@ | Set-Content -LiteralPath "$bundle/Start WaveForge.cmd" -Encoding ascii
Write-Output "Runnable build prepared in $bundle"
