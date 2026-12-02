@echo off
setlocal
REM ===================================================================
REM  ToneFigure one-click build
REM  Needs: Visual Studio 2022 (Desktop development with C++), CMake, Git
REM  Result: dist\ToneFigure.vst3
REM ===================================================================
cd /d "%~dp0"

where cmake >nul 2>nul
if errorlevel 1 (
    echo.
    echo [ERROR] CMake was not found. Install it from https://cmake.org/download/
    echo         and tick "Add CMake to the system PATH" during setup.
    goto :fail
)
where git >nul 2>nul
if errorlevel 1 (
    echo.
    echo [ERROR] Git was not found. Install it from https://git-scm.com/download/win
    goto :fail
)

echo.
echo === Step 1 of 3: configuring (first run downloads JUCE, this can take a few minutes) ===
cmake -S . -B build -G "Visual Studio 17 2022" -A x64
if errorlevel 1 (
    echo.
    echo [ERROR] Configuration failed. Is Visual Studio 2022 with the
    echo         "Desktop development with C++" workload installed?
    goto :fail
)

echo.
echo === Step 2 of 3: building ToneFigure (Release) ===
cmake --build build --config Release --target ToneFigure_VST3 --parallel
if errorlevel 1 (
    echo.
    echo [ERROR] The build failed. Scroll up to see the first error message.
    goto :fail
)

echo.
echo === Step 3 of 3: copying the plugin to the dist folder ===
set "SRC=build\ToneFigure_artefacts\Release\VST3\ToneFigure.vst3"
if not exist "%SRC%" (
    echo [ERROR] Could not find %SRC%
    goto :fail
)
if exist "dist\ToneFigure.vst3" rmdir /s /q "dist\ToneFigure.vst3"
if not exist dist mkdir dist
xcopy "%SRC%" "dist\ToneFigure.vst3\" /e /i /y /q >nul
if errorlevel 1 goto :fail

echo.
echo ===================================================================
echo  Done!  Your plugin is here:
echo     %CD%\dist\ToneFigure.vst3
echo  Copy that whole ToneFigure.vst3 folder into:
echo     C:\Program Files\Common Files\VST3\
echo ===================================================================
echo.
pause
exit /b 0

:fail
echo.
pause
exit /b 1
