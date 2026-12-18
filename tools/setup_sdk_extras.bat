@echo off
setlocal
set SRC=%~dp0..\third_party\symbian_import_libs
set DST=D:\QtSDK\Symbian\SDKs\Symbian1Qt473\epoc32\release\armv5\lib
copy /Y "%SRC%\remconcoreapi{000a0000}.dso" "%DST%\remconcoreapi{000a0000}.dso"
copy /Y "%SRC%\remconcoreapi{000a0000}.dso" "%DST%\remconcoreapi.dso"
copy /Y "%SRC%\remconinterfacebase{000a0000}.dso" "%DST%\remconinterfacebase{000a0000}.dso"
copy /Y "%SRC%\remconinterfacebase{000a0000}.dso" "%DST%\remconinterfacebase.dso"
echo Done copying RemCon import libraries to SDK armv5\lib.
