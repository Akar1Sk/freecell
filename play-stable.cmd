@echo off
cd /d "%~dp0"
freecell.exe play --click --interval 360 --delay 40 --settle 18 --verbose
pause
