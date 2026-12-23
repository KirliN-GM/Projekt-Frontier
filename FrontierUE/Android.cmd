@echo off
setlocal
set "TASK=BuildAndroid.ps1"
set "FLAGS="
if /I "%~1"=="-check" set "FLAGS=-CheckOnly"
if /I "%~1"=="-test" set "TASK=TestAndroidDevice.ps1"
if not "%~1"=="" if /I not "%~1"=="-check" if /I not "%~1"=="-test" (
    echo Android.cmd [ -check ^| -test ]
    exit /b 2
)
pushd "%~dp0" || exit /b 1
set "PSHOST=pwsh.exe"
where.exe pwsh.exe >nul 2>nul
if errorlevel 1 (
    set "PSHOST=powershell.exe"
    if exist "%~dp0Saved\AndroidQA\PowerShellPath.txt" set /p PSHOST=<"%~dp0Saved\AndroidQA\PowerShellPath.txt"
)
"%PSHOST%" -NoProfile -File "%~dp0Tools\%TASK%" %FLAGS%
set "RESULT=%ERRORLEVEL%"
popd
if "%~1"=="" pause
exit /b %RESULT%
