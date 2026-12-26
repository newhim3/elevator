@echo off
setlocal
cd /d "%~dp0"
if exist "D:\mingw64\bin\g++.exe" set "PATH=D:\mingw64\bin;%PATH%"
for %%I in (g++.exe) do set "TOOLBIN=%%~dp$PATH:I"
if not defined TOOLBIN (
    echo MinGW g++ not found.
    exit /b 1
)
g++ "-B%TOOLBIN:\=/%" -std=c++17 -O2 -Wall -Wextra -static -s main.cpp DataManager.cpp Simulator.cpp Elevator.cpp Floor.cpp Stats.cpp Visualizer2D.cpp -lgdiplus -lgdi32 -o main.exe
if errorlevel 1 exit /b 1
echo Built main.exe
