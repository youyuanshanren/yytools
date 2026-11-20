@echo off
rem One-click build for Windows/MSVC. Locates VS via vswhere, sets up env,
rem then configures + builds + tests with Ninja.
setlocal enabledelayedexpansion
set "ROOT=%~dp0.."

where cl >nul 2>nul
if errorlevel 1 (
    set "VSWHERE=%ProgramFiles(x86)%\Microsoft Visual Studio\Installer\vswhere.exe"
    for /f "usebackq delims=" %%i in (`"!VSWHERE!" -latest -property installationPath`) do set "VSDIR=%%i"
    if not defined VSDIR (
        echo Visual Studio not found. Run from a VS developer command prompt.
        exit /b 1
    )
    call "!VSDIR!\VC\Auxiliary\Build\vcvars64.bat"
    set "PATH=!VSDIR!\Common7\IDE\CommonExtensions\Microsoft\CMake\CMake\bin;!VSDIR!\Common7\IDE\CommonExtensions\Microsoft\CMake\Ninja;!PATH!"
)

rem Build dir defaults to <project>\build; override with IPB_BUILD_DIR.
rem On network shares a local build dir is strongly recommended (Ninja/MSVC
rem link steps are unreliable on mapped UNC drives).
if defined IPB_BUILD_DIR (set "BUILD=%IPB_BUILD_DIR%") else (set "BUILD=%ROOT%\build")

cmake -S "%ROOT%" -B "%BUILD%" -G Ninja -DCMAKE_BUILD_TYPE=Release
if errorlevel 1 exit /b 1
cmake --build "%BUILD%"
if errorlevel 1 exit /b 1
ctest --test-dir "%BUILD%" --output-on-failure