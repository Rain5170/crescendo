@echo off
setlocal
echo === Crescendo Symbian build ===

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

set DSTLIB=%SDKPREFIX%\epoc32\release\armv5\lib
set SRCLIB=%SRCROOT%\third_party\symbian_import_libs
if not exist "%DSTLIB%" mkdir "%DSTLIB%"
copy /Y "%SRCLIB%\remconcoreapi{000a0000}.dso" "%DSTLIB%\remconcoreapi{000a0000}.dso" >nul
copy /Y "%SRCLIB%\remconcoreapi{000a0000}.dso" "%DSTLIB%\remconcoreapi.dso" >nul
copy /Y "%SRCLIB%\remconinterfacebase{000a0000}.dso" "%DSTLIB%\remconinterfacebase{000a0000}.dso" >nul
copy /Y "%SRCLIB%\remconinterfacebase{000a0000}.dso" "%DSTLIB%\remconinterfacebase.dso" >nul

cd /d "%SRCROOT%\crescendo"

if "%1"=="qmake" (
    "%QMAKE_PATH%\qmake.exe" crescendo.pro
    exit /b %errorlevel%
)
if "%1"=="build" (
    "%MINGW_BIN%\mingw32-make.exe" release-gcce
    exit /b %errorlevel%
)
if "%1"=="clean" (
    "%MINGW_BIN%\mingw32-make.exe" clean
    exit /b %errorlevel%
)
if "%1"=="reallyclean" (
    call abld.bat reallyclean gcce urel
    exit /b %errorlevel%
)
if "%1"=="sis" (
    "%MINGW_BIN%\mingw32-make.exe" sis QT_SIS_TARGET=release-gcce
    exit /b %errorlevel%
)
if "%1"=="unsigned_sis" (
    "%MINGW_BIN%\mingw32-make.exe" unsigned_sis QT_SIS_TARGET=release-gcce
    exit /b %errorlevel%
)

echo === qmake ===
"%QMAKE_PATH%\qmake.exe" crescendo.pro
if errorlevel 1 (echo QMAKE FAILED & exit /b 1)

echo === build release-gcce ===
"%MINGW_BIN%\mingw32-make.exe" release-gcce
if errorlevel 1 (echo BUILD FAILED & exit /b 1)

echo === BUILD DONE ===
exit /b 0
