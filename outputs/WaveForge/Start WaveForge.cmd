@echo off
cd /d "%~dp0"
start "WaveForge" "%~dp0WaveForge.exe" "%~dp0samples\demo.wav"
