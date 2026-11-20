@echo off
rem Direct MSVC build (no CMake). Useful when CMake is unavailable or blocked.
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
)

if defined IPB_BUILD_DIR (set "BUILD=%IPB_BUILD_DIR%") else (set "BUILD=%ROOT%\build")
if not exist "%BUILD%" mkdir "%BUILD%"

cl /nologo /std:c++17 /EHsc /O2 /W4 /utf-8 /I "%ROOT%\include" /I "%ROOT%\examples" ^
   "%ROOT%\src\bus.cpp" "%ROOT%\src\executor.cpp" "%ROOT%\examples\module.cpp" ^
   "%ROOT%\tests\test_basic.cpp" /Fe"%BUILD%\test_basic.exe" /Fo"%BUILD%/"
if errorlevel 1 exit /b 1

cl /nologo /std:c++17 /EHsc /O2 /W4 /utf-8 /I "%ROOT%\include" ^
   "%ROOT%\src\bus.cpp" "%ROOT%\src\executor.cpp" "%ROOT%\examples\module.cpp" ^
   "%ROOT%\examples\pipeline_demo.cpp" /Fe"%BUILD%\pipeline_demo.exe" /Fo"%BUILD%/"
if errorlevel 1 exit /b 1

"%BUILD%\test_basic.exe"