@echo off
setlocal EnableExtensions EnableDelayedExpansion
rem Standalone BarryStroke Release build, test, bundle, and install.
set "PROJ=%~dp0"
if "%PROJ:~-1%"=="\" set "PROJ=%PROJ:~0,-1%"
set "BUILD_DIR=%PROJ%\build"
set "BUNDLE=%BUILD_DIR%\bundle\BarryStroke.ofx.bundle"
if not defined OFX_PLUGIN_DIR set "OFX_PLUGIN_DIR=%CommonProgramFiles%\OFX\Plugins"
if not defined BARRY_CMAKE_GENERATOR set "BARRY_CMAKE_GENERATOR=Visual Studio 17 2022"

rem Clean before configuring because CMake writes Info.plist at configure time.
if exist "%BUILD_DIR%\bundle" rmdir /s /q "%BUILD_DIR%\bundle"

echo [1/4] Configuring BarryStroke...
if defined OFX_SDK_DIR (
    cmake -S "%PROJ%" -B "%BUILD_DIR%" -G "%BARRY_CMAKE_GENERATOR%" -A x64 "-DOFX_SDK_DIR=%OFX_SDK_DIR%"
) else (
    cmake -S "%PROJ%" -B "%BUILD_DIR%" -G "%BARRY_CMAKE_GENERATOR%" -A x64
)
if errorlevel 1 goto fail

echo [2/4] Building and testing BarryStroke...
cmake --build "%BUILD_DIR%" --config Release --parallel
if errorlevel 1 goto fail
ctest --test-dir "%BUILD_DIR%" -C Release --output-on-failure
if errorlevel 1 goto fail

if not exist "%BUNDLE%\Contents\Info.plist" (
    echo ERROR: missing "%BUNDLE%\Contents\Info.plist".
    goto fail
)
if not exist "%BUNDLE%\Contents\Win64\BarryStroke.ofx" (
    echo ERROR: missing "%BUNDLE%\Contents\Win64\BarryStroke.ofx".
    goto fail
)

echo [3/4] Installing BarryStroke...
if not exist "%OFX_PLUGIN_DIR%" mkdir "%OFX_PLUGIN_DIR%"
if errorlevel 1 goto fail
if exist "%OFX_PLUGIN_DIR%\BarryStroke.ofx.bundle" rmdir /s /q "%OFX_PLUGIN_DIR%\BarryStroke.ofx.bundle"
xcopy /E /I /Y "%BUNDLE%" "%OFX_PLUGIN_DIR%\BarryStroke.ofx.bundle" >nul
if errorlevel 1 goto fail

echo [4/4] Done. Restart DaVinci Resolve completely.
exit /b 0

:fail
echo FAILED. Read the message above.
exit /b 1
