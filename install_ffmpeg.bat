@echo off
setlocal EnableExtensions
cd /d "%~dp0"
title FFmpeg Setup
if exist "%~dp0tools\ffmpeg.exe" (
  echo Local FFmpeg is already available in tools.
  pause
  exit /b 0
)
where ffmpeg.exe >nul 2>&1
if not errorlevel 1 (
  echo FFmpeg is already available on PATH.
  where ffmpeg.exe
  pause
  exit /b 0
)
where winget.exe >nul 2>&1
if errorlevel 1 (
  echo winget is unavailable. Install a Windows FFmpeg build manually.
  echo Place ffmpeg.exe and ffprobe.exe in tools.
  echo See https://ffmpeg.org/download.html
  pause
  exit /b 1
)
echo This command installs FFmpeg from the Windows Package Manager.
winget install --id Gyan.FFmpeg -e --source winget
if errorlevel 1 (
  echo Install did not complete. See README.md for manual setup.
  pause
  exit /b 1
)
echo Installation finished. Close and reopen the application and terminal
echo so they inherit the updated PATH. Alternatively copy the EXEs to tools.
pause
