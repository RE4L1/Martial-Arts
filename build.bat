@echo off
rem Builds dist\dinput8.dll (32-bit x86).
rem Needs Visual Studio 2019/2022 (or Build Tools) with "Desktop development with C++".
setlocal
set "VCVARS="
set "VSWHERE=%ProgramFiles(x86)%\Microsoft Visual Studio\Installer\vswhere.exe"
if exist "%VSWHERE%" (
  for /f "usebackq delims=" %%i in (`call "%VSWHERE%" -latest -products * -requires Microsoft.VisualStudio.Component.VC.Tools.x86.x64 -property installationPath`) do (
    if exist "%%i\VC\Auxiliary\Build\vcvars32.bat" set "VCVARS=%%i\VC\Auxiliary\Build\vcvars32.bat"
  )
)
if not defined VCVARS for %%v in (2022 2019) do for %%e in (BuildTools Community Professional Enterprise) do (
  if not defined VCVARS if exist "%ProgramFiles(x86)%\Microsoft Visual Studio\%%v\%%e\VC\Auxiliary\Build\vcvars32.bat" set "VCVARS=%ProgramFiles(x86)%\Microsoft Visual Studio\%%v\%%e\VC\Auxiliary\Build\vcvars32.bat"
  if not defined VCVARS if exist "%ProgramFiles%\Microsoft Visual Studio\%%v\%%e\VC\Auxiliary\Build\vcvars32.bat" set "VCVARS=%ProgramFiles%\Microsoft Visual Studio\%%v\%%e\VC\Auxiliary\Build\vcvars32.bat"
)
if not defined VCVARS ( echo Visual Studio C++ build tools not found. & exit /b 1 )
call "%VCVARS%" >nul 2>nul || exit /b 1
cd /d "%~dp0"
if not exist build mkdir build
if not exist dist mkdir dist
cl /nologo /O2 /W3 /MT /LD /Fobuild\ src\me_ach_restore.c /Fe:build\dinput8.dll ^
   /link /DEF:src\dinput8.def /NOLOGO shell32.lib user32.lib gdi32.lib winmm.lib || exit /b 1
copy /y build\dinput8.dll dist\dinput8.dll >nul
echo Built dist\dinput8.dll
