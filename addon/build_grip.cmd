@echo off
setlocal
cd /d "%~dp0"
set "KERO=%~dp0..\Kerosene"
if defined KEROSENE_SOURCE set "KERO=%KEROSENE_SOURCE%"
set "SDK=%KERO%\sdk\vicehook"
if not exist "%SDK%\ViceHook.def" exit /b 1
where cl.exe >nul 2>nul || (
    for /f "usebackq delims=" %%I in (`"%ProgramFiles(x86)%\Microsoft Visual Studio\Installer\vswhere.exe" -latest -products * -requires Microsoft.VisualStudio.Component.VC.Tools.x86.x64 -property installationPath`) do call "%%I\VC\Auxiliary\Build\vcvars64.bat" >nul
)
where cl.exe >nul 2>nul || exit /b 1
if not exist build mkdir build
lib /nologo /machine:x64 /def:"%SDK%\ViceHook.def" /out:build\ViceHook.lib || exit /b 1
cl /nologo /std:c++17 /O2 /W4 /WX /EHsc /MT /LD /I"%KERO%\include" /I"%SDK%\inc" grip_assist.cpp /Fo:build\ /Fe:build\VehicleAdditionals.asi /link /NOLOGO build\ViceHook.lib || exit /b 1
dumpbin /nologo /exports build\VehicleAdditionals.asi
