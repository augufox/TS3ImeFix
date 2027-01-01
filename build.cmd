@echo off
rem Builds TS3ImeFix.asi into build\ and runs the window tests.
rem Requires the Visual Studio C++ build tools (x86).
setlocal
set "compilerRoot="
for /f "tokens=*" %%i in ('"%ProgramFiles(x86)%\Microsoft Visual Studio\Installer\vswhere.exe" -latest -products * -requires Microsoft.VisualStudio.Component.VC.Tools.x86.x64 -property installationPath') do set "compilerRoot=%%i"
if not defined compilerRoot exit /b 1
call "%compilerRoot%\VC\Auxiliary\Build\vcvars32.bat" || exit /b 1
set "out=%~dp0build"
if not exist "%out%" mkdir "%out%"
pushd "%out%" || exit /b 1
set "options=/nologo /std:c++17 /utf-8 /O2 /MT /W4 /WX /DUNICODE /D_UNICODE"
cl %options% /LD "%~dp0src\TS3ImeFix.cpp" user32.lib comctl32.lib /link /OUT:TS3ImeFix.asi || exit /b 1
if not exist probe mkdir probe
cl %options% /EHsc "%~dp0tests\probe.cpp" user32.lib comctl32.lib /Fe:probe\probe.exe || exit /b 1
probe\probe.exe || exit /b 1
copy /Y probe\probe.exe probe\TS3W.exe >nul || exit /b 1
probe\TS3W.exe game || exit /b 1
copy /Y probe\probe.exe probe\TS3.exe >nul || exit /b 1
probe\TS3.exe game late || exit /b 1
popd
