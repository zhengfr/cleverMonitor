@echo off
rem ============================================================
rem  CleverMonitor build script (same behavior as build.ps1)
rem
rem  Usage:
rem    build.bat              Build the main application
rem    build.bat /tests       Build and run all unit tests
rem    build.bat /clean       Run distclean before building
rem    build.bat /debug       Build the debug configuration
rem    build.bat /?
rem
rem  Override default paths with environment variables:
rem    QT_DIR, MINGW_DIR, BUILD_ROOT, LINK_DIR
rem
rem  MinGW cannot handle non-ASCII paths reliably, so the script
rem  creates an ASCII directory junction (mklink /J, Vista+).
rem
rem  Keep this file ASCII-only: batch parsing depends on the
rem  console code page.
rem ============================================================
setlocal EnableExtensions EnableDelayedExpansion

set "PROJECT_ROOT=%~dp0"
if "%PROJECT_ROOT:~-1%"=="\" set "PROJECT_ROOT=%PROJECT_ROOT:~0,-1%"

if not defined QT_DIR set "QT_DIR=E:\pcb\.tools\Qt\5.15.2\mingw81_64"
if not defined MINGW_DIR set "MINGW_DIR=E:\pcb\.tools\Qt\Tools\mingw810_64"
if not defined LINK_DIR set "LINK_DIR=E:\pcb\.tools\clever-monitor-src"
rem Default output root: clever-monitor-core inside this project.
rem LINK_DIR points to the project but keeps the path ASCII for MinGW.
if not defined BUILD_ROOT set "BUILD_ROOT=%LINK_DIR%\clever-monitor-core"
set "CONFIG=release"
set "RUN_TESTS=0"
set "DO_CLEAN=0"

:parse_args
if "%~1"=="" goto args_done
if /i "%~1"=="/tests" (
    set "RUN_TESTS=1"
    shift
    goto parse_args
)
if /i "%~1"=="/clean" (
    set "DO_CLEAN=1"
    shift
    goto parse_args
)
if /i "%~1"=="/debug" (
    set "CONFIG=debug"
    shift
    goto parse_args
)
if /i "%~1"=="/release" (
    set "CONFIG=release"
    shift
    goto parse_args
)
if /i "%~1"=="/?" goto usage
if /i "%~1"=="-h" goto usage
if /i "%~1"=="--help" goto usage
echo Unknown argument: %~1
goto usage

:usage
echo Usage: build.bat [/tests] [/clean] [/debug^|/release]
echo   /tests    build and run all unit tests
echo   /clean    run distclean before building
echo   /debug    build the debug configuration (default: release)
exit /b 2

:args_done
if not exist "%QT_DIR%\bin\qmake.exe" (
    echo [ERROR] qmake not found: %QT_DIR%\bin\qmake.exe
    echo         Set QT_DIR to your Qt installation.
    exit /b 1
)
if not exist "%MINGW_DIR%\bin\mingw32-make.exe" (
    echo [ERROR] mingw32-make not found: %MINGW_DIR%\bin\mingw32-make.exe
    echo         Set MINGW_DIR to your MinGW installation.
    exit /b 1
)
if not exist "%PROJECT_ROOT%\CleverMonitor.pro" (
    echo [ERROR] Project file not found: %PROJECT_ROOT%\CleverMonitor.pro
    exit /b 1
)

if not exist "%LINK_DIR%\" (
    echo ==^> Creating directory junction %LINK_DIR%
    mklink /J "%LINK_DIR%" "%PROJECT_ROOT%" >nul 2>&1
    if not exist "%LINK_DIR%\" (
        echo [ERROR] Cannot create directory junction. Run manually:
        echo         mklink /J "%LINK_DIR%" "%PROJECT_ROOT%"
        exit /b 1
    )
)

set "PATH=%MINGW_DIR%\bin;%QT_DIR%\bin;%PATH%"
set "CLEVER_MONITOR_TEMPLATE_ROOT=%LINK_DIR%\data\templates"

call :build "clever-monitor-app" "%LINK_DIR%\CleverMonitor.pro"
if errorlevel 1 exit /b 1

set "APP_EXE=%LAST_BUILD_DIR%\%CONFIG%\CleverMonitor.exe"
if exist "%APP_EXE%" (
    echo Application built: %APP_EXE%
) else (
    echo [ERROR] Build finished but %APP_EXE% is missing
    exit /b 1
)

if "%RUN_TESTS%"=="0" exit /b 0

set "FAILED="
call :test core tst_template || set "FAILED=%FAILED% core"
call :test protocol tst_protocol || set "FAILED=%FAILED% protocol"
call :test transport tst_sendqueue || set "FAILED=%FAILED% transport"
call :test sensors tst_sensors || set "FAILED=%FAILED% sensors"
call :test runtime tst_runtime || set "FAILED=%FAILED% runtime"
call :test firmware tst_firmware || set "FAILED=%FAILED% firmware"
call :test web tst_web || set "FAILED=%FAILED% web"
call :test zip tst_zip || set "FAILED=%FAILED% zip"

if not "%FAILED%"=="" (
    echo Tests failed:%FAILED%
    exit /b 1
)
echo All tests passed
exit /b 0

rem ------------------------------------------------------------
rem  :build <name> <pro file>
rem  Sets LAST_BUILD_DIR on success.
rem ------------------------------------------------------------
:build
set "BUILD_NAME=%~1"
set "PRO_FILE=%~2"
set "BUILD_DIR=%BUILD_ROOT%\%BUILD_NAME%"
if not exist "%BUILD_DIR%\" md "%BUILD_DIR%"
set "MAKEFILE=Makefile.Release"
if /i "%CONFIG%"=="debug" set "MAKEFILE=Makefile.Debug"

if "%DO_CLEAN%"=="1" (
    if exist "%BUILD_DIR%\%MAKEFILE%" (
        echo ==^> Cleaning %BUILD_NAME%
        pushd "%BUILD_DIR%"
        "%MINGW_DIR%\bin\mingw32-make.exe" -f %MAKEFILE% distclean >nul 2>&1
        popd
    )
)

echo ==^> Building %BUILD_NAME% (%CONFIG%)
pushd "%BUILD_DIR%"
"%QT_DIR%\bin\qmake.exe" "%PRO_FILE%" > build-qmake.log 2>&1
if errorlevel 1 (
    type build-qmake.log
    popd
    echo [ERROR] qmake failed: %PRO_FILE%
    exit /b 1
)
"%MINGW_DIR%\bin\mingw32-make.exe" -j4 -f %MAKEFILE% > build-make.log 2>&1
if errorlevel 1 (
    type build-make.log
    popd
    echo [ERROR] Compilation failed: %BUILD_NAME%
    exit /b 1
)
popd
set "LAST_BUILD_DIR=%BUILD_DIR%"
exit /b 0

rem ------------------------------------------------------------
rem  :test <test directory> <executable name>
rem ------------------------------------------------------------
:test
set "T_NAME=%~1"
set "T_TARGET_NAME=%~2"
set "T_PRO=%LINK_DIR%\tests\%T_NAME%\%T_NAME%.pro"
if exist "%T_PRO%" goto test_have_pro
echo Skipping %T_NAME%: missing %T_PRO%
exit /b 0

:test_have_pro
call :build "clever-monitor-%T_NAME%" "%T_PRO%"
if errorlevel 1 exit /b 1

set "T_EXE=%LAST_BUILD_DIR%\%CONFIG%\%T_TARGET_NAME%.exe"
set "T_LOG=%LAST_BUILD_DIR%\test-%T_NAME%.log"
echo ==^> Running %T_TARGET_NAME%
pushd "%LAST_BUILD_DIR%"
"%T_EXE%" -o "%T_LOG%,txt" >nul 2>&1
set "T_CODE=%ERRORLEVEL%"
popd

if not "%T_CODE%"=="0" (
    type "%T_LOG%"
    echo %T_NAME% FAILED, exit code %T_CODE%
    exit /b 1
)
findstr /b /c:"Totals:" "%T_LOG%" >nul 2>&1
if errorlevel 1 (
    echo %T_NAME% passed
) else (
    for /f "delims=" %%L in ('findstr /b /c:"Totals:" "%T_LOG%"') do echo %T_NAME% passed: %%L
)
exit /b 0
