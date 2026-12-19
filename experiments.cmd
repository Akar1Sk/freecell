@echo off
cd /d "%~dp0"
g++ -O3 -std=c++20 -march=x86-64-v3 -Wall -Wextra -static -s experiments.cpp -o experiments.exe
exit /b %errorlevel%
