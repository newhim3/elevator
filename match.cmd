@echo off
setlocal
cd /d "%~dp0"
if not exist main.exe call build.cmd
if not exist main.exe exit /b 1
set "DEMO=%TEMP%\NEU-Elevator-%RANDOM%-%RANDOM%"
mkdir "%DEMO%" || exit /b 1
copy /y "examples\match.txt" "%DEMO%\data.txt" >nul || exit /b 1
echo Demo: 3 passengers. Set T=20 in menu 7, then select 8.
echo Demo data: "%DEMO%\data.txt"
pushd "%DEMO%" || exit /b 1
"%~dp0main.exe"
popd



