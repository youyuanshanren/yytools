@echo off
rem ==========================================================================
rem  yytools Windows build helper (MSVC + Qt bundled CMake/Ninja)
rem
rem  usage: build_windows_msvc.bat [configure|build|test|all]
rem         "all" is the default: configure + build + ctest
rem
rem  overridable env vars (Windows x64 defaults):
rem    SRC_DIR    source dir        (default: parent of this script)
rem    BUILD_DIR  build dir         (default: %LOCALAPPDATA%\yytools-build-msvc)
rem    QT_DIR     Qt msvc kit       (CMAKE_PREFIX_PATH)
rem    CMAKE_EXE  cmake executable
rem    NINJA_EXE  ninja executable
rem    VCVARS     vcvars64.bat path
rem
rem  NOTE: on this machine vcvars64 sometimes fails to detect the Windows SDK
rem        (WindowsSdkDir empty), which leaves LIB/INCLUDE without UCRT/UM and
rem        breaks linking with LNK1104 (kernel32.lib). This script patches the
rem        SDK paths manually when that happens.
rem ==========================================================================
setlocal
cd /d C:\

if not defined SRC_DIR    set "SRC_DIR=%~dp0.."
if not defined BUILD_DIR  set "BUILD_DIR=%LOCALAPPDATA%\yytools-build-msvc"
if not defined QT_DIR     set "QT_DIR=C:\App\Qt\6.11.2\msvc2022_64"
if not defined CMAKE_EXE  set "CMAKE_EXE=C:\App\Qt\Tools\CMake_64\bin\cmake.exe"
if not defined NINJA_EXE  set "NINJA_EXE=C:\App\Qt\Tools\Ninja\ninja.exe"
if not defined VCVARS     set "VCVARS=C:\Program Files\Microsoft Visual Studio\2022\Community\VC\Auxiliary\Build\vcvars64.bat"

if not exist "%VCVARS%" (
  echo [ERROR] vcvars64.bat not found: "%VCVARS%"
  exit /b 1
)
call "%VCVARS%"
if errorlevel 1 (
  echo [ERROR] vcvars64 init failed
  exit /b 1
)

if defined WindowsSdkDir goto :sdk_ready
echo [WARN] WindowsSdkDir is empty, patching SDK paths manually
set "SDKROOT=C:\Program Files (x86)\Windows Kits\10"
set "SDKVER=10.0.22621.0"
set "PATH=%PATH%;C:\Windows\System32;C:\Windows;%SDKROOT%\bin\%SDKVER%\x64"
set "INCLUDE=%INCLUDE%;%SDKROOT%\Include\%SDKVER%\ucrt;%SDKROOT%\Include\%SDKVER%\um;%SDKROOT%\Include\%SDKVER%\shared;%SDKROOT%\Include\%SDKVER%\winrt"
set "LIB=%LIB%;%SDKROOT%\Lib\%SDKVER%\ucrt\x64;%SDKROOT%\Lib\%SDKVER%\um\x64"
goto :sdk_patched

:sdk_ready
set "SDKROOT=%WindowsSdkDir%"
if defined WindowsSDKVersion set "SDKVER=%WindowsSDKVersion:\=%"
if not defined SDKVER set "SDKVER=10.0.22621.0"

:sdk_patched
rem CMake 的 -D 参数里反斜杠会被当成转义序列（C:\Program Files 里的 \P \1
rem 会让生成的 .cmake 语法出错），所以传给 CMake 的路径统一改成正斜杠
set "SDK_FWD=%SDKROOT:\=/%"
set "RC_EXE=%SDK_FWD%/bin/%SDKVER%/x64/rc.exe"
set "MT_EXE=%SDK_FWD%/bin/%SDKVER%/x64/mt.exe"

if "%1"=="configure" goto :configure
if "%1"=="build"     goto :build
if "%1"=="test"      goto :test
goto :all

:configure
"%CMAKE_EXE%" -S "%SRC_DIR%" -B "%BUILD_DIR%" -G Ninja ^
  -DCMAKE_BUILD_TYPE=Release ^
  -DCMAKE_PREFIX_PATH="%QT_DIR%" ^
  -DCMAKE_MAKE_PROGRAM="%NINJA_EXE%" ^
  -DCMAKE_RC_COMPILER="%RC_EXE%" ^
  -DCMAKE_MT="%MT_EXE%" ^
  -DBUILD_DEMO=ON ^
  -DBUILD_TESTS=ON
exit /b %errorlevel%

:build
"%CMAKE_EXE%" --build "%BUILD_DIR%" -- -k 0
exit /b %errorlevel%

:test
pushd "%BUILD_DIR%"
"%CMAKE_EXE%" -E echo "running ctest ..."
ctest --output-on-failure -j 4 --timeout 60
set "RC=%errorlevel%"
popd
exit /b %RC%

:all
call :configure || exit /b 1
call :build     || exit /b 1
call :test
exit /b %errorlevel%
