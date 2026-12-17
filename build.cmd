@echo off
cd /d "%~dp0"
g++ -O3 -std=c++20 -march=x86-64-v3 -Wall -Wextra -static -s -municode main.cpp -o freecell.exe -lgdiplus -lgdi32 -lwinmm -luser32
exit /b %errorlevel%
