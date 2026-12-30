@echo off
setlocal
cd /d "%~dp0"
echo Fallback build: bounded streaming and freehand, with FFmpeg QSV/CPU only.
call build.bat --safe --launch
exit /b %ERRORLEVEL%
