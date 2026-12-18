@echo off
setlocal
set SDKDRIVE=D:
if not exist "D:\QtSDK\Symbian\SDKs\Symbian1Qt473" set SDKDRIVE=C:
set SDKPREFIX=%SDKDRIVE%\QtSDK\Symbian\SDKs\Symbian1Qt473
set SYMBIANDIR=%SDKDRIVE%\QtSDK\Symbian
set EPOCROOT=\QtSDK\Symbian\SDKs\Symbian1Qt473\
set QTDIR=%SDKPREFIX%
set QMAKESPEC=%SDKPREFIX%\mkspecs\default
set QMAKE_PATH=%SDKPREFIX%\bin
set GCCPATH=%SYMBIANDIR%\tools\gcce4
set MINGW_BIN=%SDKDRIVE%\QtSDK\mingw\bin
set PATH=%SDKPREFIX%\epoc32\gcc\bin;%SDKPREFIX%\epoc32\tools;%GCCPATH%\bin;%SYMBIANDIR%\tools\perl\bin;%SYMBIANDIR%\tools\sbs\bin;%QMAKE_PATH%;%GCCPATH%\arm-none-symbianelf\bin;%QMAKESPEC%;%QTDIR%;%MINGW_BIN%;%PATH%

set SRCROOT=%~dp0
if "%SRCROOT:~-1%"=="\" set SRCROOT=%SRCROOT:~0,-1%
cd /d "%SRCROOT%\crescendo"

echo === unsigned_sis ===
"%MINGW_BIN%\mingw32-make.exe" unsigned_sis QT_SIS_TARGET=release-gcce
echo UNSIGNED_EXIT=%errorlevel%

echo === sis (self-signed) ===
"%MINGW_BIN%\mingw32-make.exe" sis QT_SIS_TARGET=release-gcce
echo SIGNED_EXIT=%errorlevel%

exit /b 0
