@echo off
setlocal
rem build-install.bat - build the Release .ofx, stage it into an OFX bundle and
rem install it into the shared OFX plug-in folder.
rem
rem Paths are relative to this script, so the checkout can live anywhere.
rem Override the install location by setting OFX_PLUGIN_DIR before running.

set "PROJ=%~dp0"
if "%PROJ:~-1%"=="\" set "PROJ=%PROJ:~0,-1%"

if not defined OFX_PLUGIN_DIR set "OFX_PLUGIN_DIR=C:\Program Files\Common Files\OFX\Plugins"
set "BUNDLE=%PROJ%\bundle\BarryStroke.ofx.bundle"
set "WIN64=%BUNDLE%\Contents\Win64"

echo [1/5] Building Release...
cmake --build "%PROJ%\build" --config Release
if errorlevel 1 goto fail

echo [2/5] Creating the bundle folder...
if not exist "%WIN64%" mkdir "%WIN64%"
if errorlevel 1 goto fail

echo [3/5] Staging into the bundle...
copy /Y "%PROJ%\build\Release\BarryStroke.ofx" "%WIN64%\" >nul
if errorlevel 1 goto fail

echo [4/5] Installing into %OFX_PLUGIN_DIR% ...
rem xcopy needs the destination to exist, or it prompts to treat it as a file.
if not exist "%OFX_PLUGIN_DIR%" mkdir "%OFX_PLUGIN_DIR%"
xcopy /E /I /Y "%BUNDLE%" "%OFX_PLUGIN_DIR%\BarryStroke.ofx.bundle"
if errorlevel 1 goto fail

echo [5/5] Clearing the old debug log...
if exist "%PROJ%\log.txt" del "%PROJ%\log.txt"

echo.
echo DONE: built, staged and installed to "%OFX_PLUGIN_DIR%\BarryStroke.ofx.bundle"
echo Restart DaVinci Resolve to pick up the new build.
exit /b 0

:fail
echo.
echo FAILED. Read the message above. Later steps were not run.
echo If step 1 failed, the build folder may not exist yet. Configure it once with:
echo   cmake -S "%PROJ%" -B "%PROJ%\build" -DOFX_SDK_DIR="..\openfx"
exit /b 1
