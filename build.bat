@echo off
setlocal
set "VSWHERE=%ProgramFiles(x86)%\Microsoft Visual Studio\Installer\vswhere.exe"
set "VSDIR="
if exist "%VSWHERE%" (
    for /f "usebackq delims=" %%i in (`"%VSWHERE%" -latest -products * -requires Microsoft.VisualStudio.Component.VC.Tools.x86.x64 -property installationPath`) do set "VSDIR=%%i"
)
if "%VSDIR%"=="" (
    echo [Error] Visual Studio C++ build tools not found.
    echo Please install Visual Studio 2019/2022 with Desktop development with C++.
    exit /b 1
)
call "%VSDIR%\VC\Auxiliary\Build\vcvars64.bat" >nul || exit /b 1
cd /d "%~dp0"
rc /nologo UsageWidget.rc || exit /b 1
cl /nologo /c /O1 /GL /MT /std:c11 /experimental:c11atomics /utf-8 /w third_party\quickjs\quickjs-amalgam.c /Fo:quickjs.obj || exit /b 1
cl /nologo /O1 /GL /MT /EHsc /utf-8 /W3 /DUNICODE /D_UNICODE UsageWidget.cpp quickjs.obj UsageWidget.res /Fe:UsageWidget.exe /link /LTCG /MANIFEST:NO /SUBSYSTEM:WINDOWS /OPT:REF /OPT:ICF || exit /b 1
del /q *.obj *.res 2>nul
echo Build OK
