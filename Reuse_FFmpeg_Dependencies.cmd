@echo off
setlocal DisableDelayedExpansion
title Geo Instant Screen Capture - Reuse FFmpeg Dependencies
set "GEO_APP_ROOT=%~dp0"
set "GEO_REUSE_COPY="
set "GEO_REUSE_SOURCE="
if /i "%~1"=="--copy" (
    set "GEO_REUSE_COPY=1"
    set "GEO_REUSE_SOURCE=%~2"
) else (
    set "GEO_REUSE_SOURCE=%~1"
)
"%SystemRoot%\System32\WindowsPowerShell\v1.0\powershell.exe" -NoLogo -NoProfile -ExecutionPolicy Bypass -File "%~dp0Reuse_FFmpeg_Dependencies.ps1"
set "RC=%ERRORLEVEL%"
echo.
echo Exit code: %RC%
pause
exit /b %RC%
