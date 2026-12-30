@echo off
setlocal EnableExtensions DisableDelayedExpansion
cd /d "%~dp0"
set "CXX="
if exist "D:\msys64\ucrt64\bin\g++.exe" set "CXX=D:\msys64\ucrt64\bin\g++.exe"
if not defined CXX if exist "C:\msys64\ucrt64\bin\g++.exe" set "CXX=C:\msys64\ucrt64\bin\g++.exe"
if not defined CXX for /f "delims=" %%G in ('where g++.exe 2^>nul') do if not defined CXX set "CXX=%%G"
if not defined CXX (
  echo Compiler unavailable.
  pause
  exit /b 1
)
for %%G in ("%CXX%") do set "PATH=%%~dpG;%PATH%"
if not exist "dist" mkdir "dist"
"%CXX%" -std=c++20 -O2 -Wall -Wextra -static tests\core_test.cpp -o dist\core_test.exe
if errorlevel 1 exit /b 1
dist\core_test.exe
if errorlevel 1 (
  echo Tests failed.
  pause
  exit /b 1
)
"%CXX%" -std=c++20 -O2 -Wall -Wextra -static tests\audio_test.cpp -o dist\audio_test.exe
if errorlevel 1 (
  echo Audio test compilation failed.
  pause
  exit /b 1
)
dist\audio_test.exe
if errorlevel 1 (
  echo Audio regression tests failed.
  pause
  exit /b 1
)
"%CXX%" -std=c++20 -O2 -Wall -Wextra -static -D_WIN32_WINNT=0x0A00 -finput-charset=UTF-8 tests\preferences_test.cpp -o dist\preferences_test.exe
if errorlevel 1 (
  echo Settings test compilation failed.
  pause
  exit /b 1
)
dist\preferences_test.exe
if errorlevel 1 (
  echo Settings regression tests failed.
  pause
  exit /b 1
)
"%CXX%" -std=c++20 -O2 -Wall -Wextra -static tests\annotation_test.cpp -o dist\annotation_test.exe
if errorlevel 1 (
  echo Annotation test compilation failed.
  pause
  exit /b 1
)
dist\annotation_test.exe
if errorlevel 1 (
  echo Annotation regression tests failed.
  pause
  exit /b 1
)
"%CXX%" -std=c++20 -O2 -Wall -Wextra -static -finput-charset=UTF-8 tests\region_selector_test.cpp -o dist\region_selector_test.exe
if errorlevel 1 (
  echo Region selector test compilation failed.
  pause
  exit /b 1
)
dist\region_selector_test.exe
if errorlevel 1 (
  echo Region selector regression tests failed.
  pause
  exit /b 1
)
"%CXX%" -std=c++20 -O2 -Wall -Wextra -static -finput-charset=UTF-8 tests\quality_test.cpp -o dist\quality_test.exe
if errorlevel 1 (
  echo Quality test compilation failed.
  pause
  exit /b 1
)
dist\quality_test.exe
if errorlevel 1 (
  echo Quality regression tests failed.
  pause
  exit /b 1
)
echo Testing Win32 header and legacy macro compatibility...
"%CXX%" -std=c++20 -O2 -Wall -Wextra -static -D_WIN32_WINNT=0x0A00 -finput-charset=UTF-8 tests\win32_macro_test.cpp -o dist\win32_macro_test.exe
if errorlevel 1 (
  echo Win32 macro compatibility test compilation failed.
  pause
  exit /b 1
)
dist\win32_macro_test.exe
if errorlevel 1 (
  echo Win32 macro compatibility regression failed.
  pause
  exit /b 1
)
echo Testing capture compatibility and custom scaling...
"%CXX%" -std=c++20 -O2 -Wall -Wextra -static -finput-charset=UTF-8 tests\capture_compat_test.cpp -o dist\capture_compat_test.exe
if errorlevel 1 (
  echo Capture compatibility test compilation failed.
  pause
  exit /b 1
)
dist\capture_compat_test.exe
if errorlevel 1 (
  echo Capture compatibility tests failed.
  pause
  exit /b 1
)
echo Testing freehand masking and native region encoding...
"%CXX%" -std=c++20 -O2 -Wall -Wextra -static -finput-charset=UTF-8 tests\freehand_test.cpp -o dist\freehand_test.exe
if errorlevel 1 exit /b 1
dist\freehand_test.exe
if errorlevel 1 exit /b 1
echo Testing bounded live streaming queue and MP4 arguments...
"%CXX%" -std=c++20 -O2 -Wall -Wextra -static -finput-charset=UTF-8 tests\stream_test.cpp -o dist\stream_test.exe
if errorlevel 1 exit /b 1
dist\stream_test.exe
if errorlevel 1 exit /b 1
echo Testing Smart Brush mask and adaptive frame scheduling...
"%CXX%" -std=c++20 -O2 -Wall -Wextra -static -finput-charset=UTF-8 tests\brush_test.cpp -o dist\brush_test.exe
if errorlevel 1 exit /b 1
dist\brush_test.exe
if errorlevel 1 exit /b 1
echo Testing closed-shape interior fill, eraser history and exterior masking...
"%CXX%" -std=c++20 -O2 -Wall -Wextra -static -finput-charset=UTF-8 tests\interior_fill_test.cpp -o dist\interior_fill_test.exe
if errorlevel 1 exit /b 1
dist\interior_fill_test.exe
if errorlevel 1 exit /b 1
echo Testing face-gated timeline and synchronized audio slicing...
"%CXX%" -std=c++20 -O2 -Wall -Wextra -static -finput-charset=UTF-8 tests\face_timeline_test.cpp -o dist\face_timeline_test.exe
if errorlevel 1 exit /b 1
dist\face_timeline_test.exe
if errorlevel 1 exit /b 1
echo Testing independent audio continuity and missing-face fallback frames...
"%CXX%" -std=c++20 -O2 -Wall -Wextra -static -finput-charset=UTF-8 tests\face_continuity_test.cpp -o dist\face_continuity_test.exe
if errorlevel 1 exit /b 1
dist\face_continuity_test.exe
if errorlevel 1 exit /b 1
echo Testing advanced tracking timing, buffering, crop and preferences...
"%CXX%" -std=c++20 -O2 -Wall -Wextra -static -finput-charset=UTF-8 tests\tracking_test.cpp -o dist\tracking_test.exe
if errorlevel 1 exit /b 1
dist\tracking_test.exe
if errorlevel 1 exit /b 1
echo Testing verified tracking persistence, async queue, backend and timestamp recovery...
"%CXX%" -std=c++20 -O2 -Wall -Wextra -static -finput-charset=UTF-8 tests\async_tracking_test.cpp -o dist\async_tracking_test.exe
if errorlevel 1 exit /b 1
dist\async_tracking_test.exe
if errorlevel 1 exit /b 1
echo All regression tests passed.
pause
