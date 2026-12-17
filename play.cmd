@echo off
cd /d "%~dp0"
freecell.exe play --click --interval 270 --delay 34 --settle 14 --verbose
pause
