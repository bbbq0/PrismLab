@echo off
setlocal
cd /d "%~dp0"
if not exist build mkdir build
set "TEMP=%CD%\build"
set "TMP=%TEMP%"
if not defined VSCMD_VER call "%ProgramFiles%\Microsoft Visual Studio\2022\Community\VC\Auxiliary\Build\vcvars64.bat"
if errorlevel 1 exit /b 1
cl /nologo /std:c++17 /utf-8 /O2 /EHsc /W4 /DUNICODE /D_UNICODE /Fo:build\lab.obj /Fe:PrismLab.exe lab.cpp user32.lib gdi32.lib gdiplus.lib comdlg32.lib shell32.lib /link /SUBSYSTEM:WINDOWS
