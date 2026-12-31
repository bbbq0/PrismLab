@echo off
setlocal
cd /d "%~dp0"
if not exist "CIE_xyz_1931_2deg.csv" goto missing
if exist "PrismLab.exe" goto launch
if not exist "build.cmd" goto missing
call build.cmd
if errorlevel 1 exit /b 1
:launch
start "" "PrismLab.exe"
exit /b 0
:missing
echo Extract the complete Windows ZIP before running Play.cmd.
pause
exit /b 1
