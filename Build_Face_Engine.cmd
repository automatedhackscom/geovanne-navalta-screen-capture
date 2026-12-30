@echo off
setlocal EnableExtensions DisableDelayedExpansion
cd /d "%~dp0" || exit /b 1
title Geo Instant Screen Capture 1.5.4 - Face Engine Build
call "%~dp0scripts\Find_UCRT64.cmd"
if errorlevel 1 goto fail
echo [MSYS2] "%MSYS_ROOT%"
set "MSYSTEM=UCRT64"
set "CHERE_INVOKING=1"
set "MSYS2_PATH_TYPE=minimal"
"%MSYS_ROOT%\usr\bin\bash.exe" -lc "bash scripts/build_face_engine.sh"
set "RC=%errorlevel%"
if not "%RC%"=="0" goto buildfail
echo [PASS] Face engine built, verified and published.
echo Run Build_and_Run.cmd to build and launch the main application.
echo Log: logs\face_engine_build.log
pause
exit /b 0
:fail
set "RC=1"
:buildfail
echo [ERROR] Face engine setup failed with exit code %RC%.
echo Review the stage-specific error above and logs\face_engine_build.log if present.
echo Do not reinstall working dependencies unless the log says they are missing.
pause
exit /b %RC%
