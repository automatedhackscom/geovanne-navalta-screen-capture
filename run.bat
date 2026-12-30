@echo off
setlocal EnableExtensions
cd /d "%~dp0"
if not exist "dist\GeoInstantScreenCapture.exe" goto build
if not exist "dist\version.txt" goto build
findstr /x /c:"1.5.4" "dist\version.txt" >nul
if errorlevel 1 goto build
start "" "%~dp0dist\GeoInstantScreenCapture.exe"
exit /b 0
:build
call build.bat --launch
exit /b %errorlevel%
