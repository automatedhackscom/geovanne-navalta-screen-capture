@echo off
rem Called by face setup/build scripts. Prefer the explicit MSYS_ROOT if valid.
if defined MSYS_ROOT if exist "%MSYS_ROOT%\usr\bin\bash.exe" if exist "%MSYS_ROOT%\ucrt64\bin\g++.exe" exit /b 0
set "MSYS_ROOT="
for %%R in ("D:\msys64" "C:\msys64" "%USERPROFILE%\msys64" "%LOCALAPPDATA%\msys64") do if not defined MSYS_ROOT if exist "%%~R\usr\bin\bash.exe" if exist "%%~R\ucrt64\bin\g++.exe" set "MSYS_ROOT=%%~R"
if defined MSYS_ROOT exit /b 0
rem Discover a UCRT64 GCC already on PATH, but never accept MINGW64 or CLANG64.
for /f "delims=" %%G in ('where g++.exe 2^>nul') do if not defined MSYS_ROOT call :candidate "%%~dpG"
if defined MSYS_ROOT exit /b 0
echo [ERROR] MSYS2 UCRT64 GCC not found. Set MSYS_ROOT to your MSYS2 root.
exit /b 1
:candidate
for %%R in ("%~1..\..") do if exist "%%~fR\usr\bin\bash.exe" if exist "%%~fR\ucrt64\bin\g++.exe" set "MSYS_ROOT=%%~fR"
exit /b 0
