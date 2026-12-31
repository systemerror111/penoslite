@echo off
rem Install PenOS Lite. Usage: install.cmd  [-Restore] [-NoReboot] [-Serial <id>]
powershell -NoProfile -ExecutionPolicy Bypass -File "%~dp0install.ps1" %*
