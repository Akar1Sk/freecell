@echo off
cd /d "%~dp0"
freecell.exe play --click --interval 245 --delay 12 --settle 2 --verbose
pause
