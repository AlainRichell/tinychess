@echo off
rem Builds tinychess.exe: a single statically linked binary, no runtime to ship.
setlocal enabledelayedexpansion
set "ROOT=%~dp0"
set "VCVARS=C:\Program Files (x86)\Microsoft Visual Studio\2022\BuildTools\VC\Auxiliary\Build\vcvars64.bat"

if not exist "%VCVARS%" (
  set "VSWHERE=%ProgramFiles(x86)%\Microsoft Visual Studio\Installer\vswhere.exe"
  set "VS="
  for /f "usebackq tokens=*" %%i in (`"%VSWHERE%" -latest -products * -requires Microsoft.VisualStudio.Component.VC.Tools.x86.x64 -property installationPath 2^>nul`) do set "VS=%%i"
  if not defined VS (
    echo No encontre el toolset de C++. Instala Visual Studio Build Tools 2022 con la carga "Desarrollo de escritorio con C++".
    exit /b 1
  )
  set "VCVARS=!VS!\VC\Auxiliary\Build\vcvars64.bat"
)

call "%VCVARS%" >nul
if errorlevel 1 (
  echo No pude inicializar el entorno de Visual Studio.
  exit /b 1
)

cd /d "%ROOT%"
if not exist "%ROOT%obj" mkdir "%ROOT%obj"

rc /nologo /fo "%ROOT%obj\tinychess.res" "%ROOT%tinychess.rc"
if errorlevel 1 (
  echo Fallo la compilacion de recursos.
  exit /b 1
)

cl /nologo /utf-8 /O2 /MT /EHsc /W4 /std:c++17 ^
   "%ROOT%tinychess.cpp" /Fe:"%ROOT%tinychess.exe" /Fo:"%ROOT%obj\\" ^
   /link /SUBSYSTEM:WINDOWS /OPT:REF /OPT:ICF /INCREMENTAL:NO ^
   "%ROOT%obj\tinychess.res" ^
   user32.lib gdi32.lib shell32.lib shlwapi.lib advapi32.lib windowscodecs.lib ole32.lib ws2_32.lib iphlpapi.lib
if errorlevel 1 (
  echo Fallo la compilacion.
  exit /b 1
)

for %%f in ("%ROOT%tinychess.exe") do echo Listo: %%~ff  (%%~zf bytes)
