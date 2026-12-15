@echo off
setlocal enabledelayedexpansion
title FocusX - Qt build
REM ============================================================
REM  FocusX (Qt 6 / QML) build for Windows + MinGW from C:\Qt
REM  Edit QT_VER / QT_ROOT below if yours differ.
REM  Output: dist\FocusX\FocusX.exe  (+ dist\FocusX.zip)
REM ============================================================
set QT_VER=6.12.1
set QT_ROOT=C:\Qt
set QT_KIT=%QT_ROOT%\%QT_VER%\mingw_64

if not exist "%QT_KIT%\bin\qmake.exe" (
  echo [!] Qt kit not found at %QT_KIT%
  echo     Open Qt Maintenance Tool and install "MinGW 64-bit" for %QT_VER%, or edit QT_VER in this file.
  pause & exit /b 1
)

REM --- find the MinGW toolchain, CMake and Ninja that ship with Qt ---
set MINGW=
for /d %%D in ("%QT_ROOT%\Tools\mingw*_64") do set MINGW=%%D
set CMAKEDIR=
for /d %%D in ("%QT_ROOT%\Tools\CMake*") do set CMAKEDIR=%%D\bin
set NINJADIR=
for /d %%D in ("%QT_ROOT%\Tools\Ninja") do set NINJADIR=%%D

if "%MINGW%"=="" ( echo [!] No MinGW under %QT_ROOT%\Tools & pause & exit /b 1 )
set PATH=%MINGW%\bin;%QT_KIT%\bin;%CMAKEDIR%;%NINJADIR%;%PATH%
echo Using MinGW: %MINGW%

cd /d "%~dp0"
if exist build rmdir /s /q build
cmake -S . -B build -G Ninja -DCMAKE_BUILD_TYPE=Release -DCMAKE_PREFIX_PATH="%QT_KIT%" -DCMAKE_C_COMPILER="%MINGW%\bin\gcc.exe" -DCMAKE_CXX_COMPILER="%MINGW%\bin\g++.exe"
if errorlevel 1 ( echo [!] CMake configure failed & pause & exit /b 1 )
cmake --build build --parallel
if errorlevel 1 ( echo [!] Build failed & pause & exit /b 1 )

REM --- bundle Qt DLLs, QML modules and plugins next to the exe ---
if exist dist rmdir /s /q dist
mkdir dist\FocusX
copy /y build\FocusX.exe dist\FocusX\ >nul
"%QT_KIT%\bin\windeployqt.exe" --release --qmldir qml --no-translations --no-system-d3d-compiler dist\FocusX\FocusX.exe
if errorlevel 1 ( echo [!] windeployqt failed & pause & exit /b 1 )

powershell -NoProfile -Command "Compress-Archive -Path 'dist\FocusX\*' -DestinationPath 'dist\FocusX.zip' -Force"
echo.
echo ===== DONE =====
echo   dist\FocusX\FocusX.exe
echo   dist\FocusX.zip  (share this one)
pause
