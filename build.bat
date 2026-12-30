@echo off
setlocal EnableExtensions DisableDelayedExpansion
cd /d "%~dp0"
title Geo Instant Screen Capture - Build
echo Building Geo Instant Screen Capture v1.5.4 (Windows x64)
set "GEO_GPU_FLAGS="
set "GEO_GPU_LIBS=-ld3d11 -ldxgi -ld3dcompiler -lmfplat -lmfreadwrite -lmfuuid -lmf"
if /i "%~1"=="--safe" (
  set "GEO_GPU_FLAGS=-DGEO_SAFE_STREAMING_BUILD"
  set "GEO_GPU_LIBS="
  echo SAFE STREAMING BUILD - GDI capture, FFmpeg QSV/CPU streaming. Native GPU surface disabled.
)
set "CXX="
if exist "D:\msys64\ucrt64\bin\g++.exe" set "CXX=D:\msys64\ucrt64\bin\g++.exe"
if not defined CXX if exist "C:\msys64\ucrt64\bin\g++.exe" set "CXX=C:\msys64\ucrt64\bin\g++.exe"
if not defined CXX for /f "delims=" %%G in ('where g++.exe 2^>nul') do if not defined CXX set "CXX=%%G"
if not defined CXX (
  echo ERROR: GCC/MinGW-w64 not found.
  echo Install MSYS2 UCRT64 GCC. See README.md.
  pause
  exit /b 1
)
for %%G in ("%CXX%") do set "COMPILER_DIR=%%~dpG"
set "PATH=%COMPILER_DIR%;%PATH%"
if not exist "dist" mkdir "dist"
echo Using %CXX%
if not exist "%COMPILER_DIR%windres.exe" (
  echo ERROR: windres.exe was not found beside the compiler.
  echo Install mingw-w64-ucrt-x86_64-binutils using MSYS2.
  pause
  exit /b 1
)
"%COMPILER_DIR%windres.exe" -I src -i src\app.rc -o dist\app-res.new.o -O coff
if errorlevel 1 (
  echo Resource compilation failed.
  pause
  exit /b 1
)
"%CXX%" -std=c++20 -O2 -Wall -Wextra -D_WIN32_WINNT=0x0A00 -finput-charset=UTF-8 %GEO_GPU_FLAGS% -municode -mwindows -static -static-libgcc -static-libstdc++ src\main.cpp dist\app-res.new.o -o dist\GeoInstantScreenCapture.new.exe -lcomctl32 -lshell32 -lole32 -lgdi32 -luser32 -luuid -lcomdlg32 %GEO_GPU_LIBS% -lpsapi -lpdh
if errorlevel 1 (
  echo Build failed. Review the compiler messages above.
  pause
  exit /b 1
)
move /y "dist\GeoInstantScreenCapture.new.exe" "dist\GeoInstantScreenCapture.exe" >nul
if errorlevel 1 (
  echo ERROR: Cannot publish new executable. Close the running app and retry.
  pause
  exit /b 1
)
move /y "dist\app-res.new.o" "dist\app-res.o" >nul
> "dist\version.txt" echo 1.5.4
if errorlevel 1 (
  echo ERROR: Could not write build version marker.
  pause
  exit /b 1
)
echo Build complete: dist\GeoInstantScreenCapture.exe
if /i "%~1"=="--launch" goto launch
if /i "%~2"=="--launch" goto launch
pause
exit /b 0
:launch
(
  start "" "%~dp0dist\GeoInstantScreenCapture.exe"
  if errorlevel 1 exit /b 1
  exit /b 0
)
