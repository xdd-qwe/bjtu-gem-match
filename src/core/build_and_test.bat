@echo off
setlocal
cd /d "%~dp0"

where g++ >nul 2>nul
if errorlevel 1 (
    echo [ERROR] g++ was not found in PATH.
    exit /b 1
)

echo [BUILD] CoreEngine + CoreSelfTest
g++ -std=c++17 -Wall -Wextra -Wpedantic -O2 CoreEngine.cpp CoreSelfTest.cpp -o CoreSelfTest.exe
if errorlevel 1 (
    echo [ERROR] build failed.
    exit /b 1
)

echo [RUN] CoreSelfTest.exe
CoreSelfTest.exe
exit /b %errorlevel%
