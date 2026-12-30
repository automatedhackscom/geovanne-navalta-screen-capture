@echo off
setlocal EnableExtensions
cd /d "%~dp0"
call build.bat --launch
if errorlevel 1 (
  echo Build or launch failed. Review the messages above.
  pause
  exit /b 1
)
exit /b 0
