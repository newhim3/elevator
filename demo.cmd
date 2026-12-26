@echo off
setlocal
cd /d "%~dp0"
if not exist main.exe call build.cmd
if not exist main.exe exit /b 1
set "DEMO=%TEMP%\NEU-Elevator-%RANDOM%-%RANDOM%"
mkdir "%DEMO%" || exit /b 1
copy /y "examples\peak.txt" "%DEMO%\data.txt" >nul || exit /b 1
echo Demo: 33 passengers. Select 8 to start.
echo Demo data: "%DEMO%\data.txt"
pushd "%DEMO%" || exit /b 1
"%~dp0main.exe"
popd
