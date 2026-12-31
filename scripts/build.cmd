@echo off
rem Build PenOS Lite. Bypass PowerShell execution policy for this script only.
powershell -NoProfile -ExecutionPolicy Bypass -File "%~dp0build.ps1" %*
