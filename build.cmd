@echo off
setlocal
if "%~1"=="" (
    echo Usage: build.cmd "path\to\reshade\include"
    exit /b 1
)
if not exist "%~f1\reshade.hpp" (
    echo The supplied folder must contain reshade.hpp.
    exit /b 1
)
set "SDK_INCLUDE=%~f1"
if /i not "%VSCMD_ARG_TGT_ARCH%"=="x64" (
    echo Run this script from an x64 Native Tools Command Prompt for Visual Studio.
    exit /b 1
)
set "OUT=%~dp0build"
if not exist "%OUT%" mkdir "%OUT%"
if errorlevel 1 exit /b 1
set "TEMP=%OUT%"
set "TMP=%OUT%"
pushd "%OUT%"
cl /nologo /LD /MD /O2 /W4 /WX /EHsc /std:c++20 /I"%SDK_INCLUDE%" "%~dp0src\bedrock_zoom.cpp" /link /OUT:BedrockHoldZoom.addon64 user32.lib bcrypt.lib
set "BUILD_RESULT=%ERRORLEVEL%"
popd
exit /b %BUILD_RESULT%
