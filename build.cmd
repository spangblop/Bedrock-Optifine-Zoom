@echo off
setlocal
if "%~2"=="" (
    echo Usage: build.cmd "path\to\reshade\include" "path\to\imgui"
    exit /b 1
)
if not exist "%~f1\reshade.hpp" (
    echo The supplied folder must contain reshade.hpp.
    exit /b 1
)
set "SDK_INCLUDE=%~f1"
if not exist "%~f2\imgui.h" (
    echo The second folder must contain Dear ImGui 1.92.5 headers.
    exit /b 1
)
set "IMGUI_INCLUDE=%~f2"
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
cl /nologo /LD /MD /O2 /W4 /WX /EHsc /std:c++20 /I"%IMGUI_INCLUDE%" /I"%SDK_INCLUDE%" "%~dp0src\bedrock_zoom.cpp" /link /OUT:BedrockHoldZoom.addon64 user32.lib
set "BUILD_RESULT=%ERRORLEVEL%"
popd
exit /b %BUILD_RESULT%
