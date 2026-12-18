@echo off
setlocal
set QTDIR=C:\Qt\4.8.7
set PATH=%QTDIR%\bin;D:\Tools\mingw32\bin;C:\Windows\system32;C:\Windows

set SRCROOT=%~dp0
if "%SRCROOT:~-1%"=="\" set SRCROOT=%SRCROOT:~0,-1%
set TARGET_DIR=%SRCROOT%\crescendo
if "%1"=="unit" set TARGET_DIR=%SRCROOT%\tests\unit

cd /d "%TARGET_DIR%"
if "%1"=="unit" (
    qmake.exe unit.pro
    if errorlevel 1 exit /b %ERRORLEVEL%
    mingw32-make release
    exit /b %ERRORLEVEL%
)
if "%1"=="clean" (
    mingw32-make clean
    exit /b %ERRORLEVEL%
)
qmake.exe crescendo.pro
if errorlevel 1 exit /b %ERRORLEVEL%
mingw32-make release
exit /b %ERRORLEVEL%
