@echo off
REM build_and_run.bat - build and run the Crescendo DSP smoke test.
REM Requires g++ (MinGW-w64) on PATH, e.g. winlibs. Static link produces a
REM self-contained exe (no MinGW runtime DLLs needed at run time).

setlocal enabledelayedexpansion
set "HERE=%~dp0"
set "SRC=%HERE%..\..\crescendo\src"

echo Building DSP smoke test...
g++ -O2 -std=c++11 -Wall -static -static-libgcc -static-libstdc++ ^
  -I"%SRC%\dsp" -I"%SRC%\audio" ^
  "%HERE%dsp_selftest.cpp" ^
  "%SRC%\dsp\Biquad.cpp" "%SRC%\dsp\EqEngine.cpp" "%SRC%\dsp\DreEngine.cpp" "%SRC%\dsp\HrtfEngine.cpp" ^
  "%SRC%\audio\Resampler.cpp" ^
  -o "%HERE%dsp_selftest.exe"

if errorlevel 1 (
  echo.
  echo Build FAILED.
  exit /b 1
)

echo Running...
"%HERE%dsp_selftest.exe"
set "RC=%ERRORLEVEL%"
echo.
echo Exit code: %RC%
endlocal & exit /b %RC%
