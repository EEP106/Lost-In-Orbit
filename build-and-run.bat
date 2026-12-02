@echo off
setlocal EnableExtensions
cd /d "%~dp0"

rem ---------------------------------------------------------------------------
rem  Moon & Shadow - one-click build and run for Windows.
rem  Double-click this file. Everything after the first run is incremental.
rem  Pass "debug" as an argument to build the debug configuration instead.
rem ---------------------------------------------------------------------------

set "PRESET=release"
set "EXE=build\release\MoonShadow.exe"
if /i "%~1"=="debug" (
  set "PRESET=default"
  set "EXE=build\MoonShadow.exe"
)

echo.
echo  Moon ^& Shadow - building (%PRESET%)
echo.

rem --- Locate Visual Studio Build Tools / Visual Studio -----------------------
set "VSDIR="
set "VSWHERE=%ProgramFiles(x86)%\Microsoft Visual Studio\Installer\vswhere.exe"
if exist "%VSWHERE%" for /f "usebackq delims=" %%i in (`"%VSWHERE%" -latest -products * -requires Microsoft.VisualStudio.Component.VC.Tools.x86.x64 -property installationPath`) do set "VSDIR=%%i"

if defined VSDIR goto have_vs
where cl.exe >nul 2>nul && goto have_msvc

echo  Visual Studio Build Tools were not found.
echo.
echo  Install "Visual Studio Build Tools 2022" and select the
echo  "Desktop development with C++" workload:
echo.
echo      https://aka.ms/vs/17/release/vs_BuildTools.exe
echo.
echo  Then run this file again.
echo.
start "" "https://aka.ms/vs/17/release/vs_BuildTools.exe"
pause
exit /b 1

:have_vs
echo  Using Visual Studio at %VSDIR%
call "%VSDIR%\VC\Auxiliary\Build\vcvars64.bat" >nul 2>nul
cd /d "%~dp0"
set "PATH=%VSDIR%\Common7\IDE\CommonExtensions\Microsoft\CMake\CMake\bin;%VSDIR%\Common7\IDE\CommonExtensions\Microsoft\CMake\Ninja;%PATH%"
where cl.exe >nul 2>nul
if errorlevel 1 (
  echo  The C++ compiler is missing from that installation.
  echo  Re-run the Visual Studio installer and select
  echo  "Desktop development with C++", then try again.
  pause
  exit /b 1
)

:have_msvc
where git >nul 2>nul
if errorlevel 1 (
  echo  Git was not found. CMake needs it to download SDL and ImGui.
  echo.
  echo  Install Git for Windows: https://git-scm.com/download/win
  echo  Then run this file again.
  echo.
  start "" "https://git-scm.com/download/win"
  pause
  exit /b 1
)
where cmake >nul 2>nul
if errorlevel 1 goto missing_cmake
where ninja >nul 2>nul
if errorlevel 1 goto missing_cmake

echo  Configuring. The first run downloads SDL and ImGui, which takes a few minutes...
cmake --preset %PRESET%
if errorlevel 1 goto failed

echo.
echo  Compiling...
cmake --build --preset %PRESET%
if errorlevel 1 goto failed

echo.
echo  Starting the game...
start "" "%EXE%"
exit /b 0

:missing_cmake
echo  CMake or Ninja was not found.
echo.
echo  Re-run the Visual Studio installer, choose "Modify" and make sure
echo  "C++ CMake tools for Windows" is checked, then try again.
pause
exit /b 1

:failed
echo.
echo  Build failed. Scroll up for the first error message.
echo  The most common causes:
echo    - no internet connection during the first run (dependency download)
echo    - Visual Studio is missing the "Desktop development with C++" workload
echo.
pause
exit /b 1
