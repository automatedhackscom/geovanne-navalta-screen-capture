@echo off
setlocal EnableExtensions DisableDelayedExpansion
cd /d "%~dp0" || exit /b 1
echo Installs missing free OpenCV UCRT64 packages and two local ONNX models.
echo This may use internet access and install large MSYS2 dependencies.
echo No API key, uploads, or paid services are used.
choice /C YN /M "Continue"
if errorlevel 2 exit /b 0
call "%~dp0scripts\Find_UCRT64.cmd"
if errorlevel 1 goto fail
set "MSYSTEM=UCRT64"
set "CHERE_INVOKING=1"
set "MSYS2_PATH_TYPE=minimal"
"%MSYS_ROOT%\usr\bin\bash.exe" -lc "pacman -S --needed mingw-w64-ucrt-x86_64-opencv mingw-w64-ucrt-x86_64-pkgconf"
if errorlevel 1 (
 echo [ERROR] OpenCV installation failed. Review pacman output.
 goto fail
)
powershell.exe -NoProfile -ExecutionPolicy Bypass -File "%~dp0Install_Face_Models.ps1"
if errorlevel 1 (
 echo [ERROR] Model acquisition or integrity check failed.
 goto fail
)
call "%~dp0Build_Face_Engine.cmd"
exit /b %errorlevel%
:fail
pause
exit /b 1
