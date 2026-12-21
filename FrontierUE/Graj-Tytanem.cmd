@echo off
setlocal
set "UE=%USERPROFILE%\Epic Games\UE_5.9\Engine\Binaries\Win64\UnrealEditor.exe"
set "GAME=%~dp0Saved\Preview\ArsenalPreview.uproject"
if not exist "%UE%" (
    echo Nie znaleziono Unreal Engine 5.9 w "%UE%".
    echo Wskaz miejsce instalacji w Tools\Preview.ps1 za pomoca parametru -UnrealRoot.
    goto failed
)
if not exist "%GAME%" (
    echo Brak lokalnego podgladu. Uruchom najpierw Tools\Preview.ps1 -PrepareOnly.
    goto failed
)
if /I "%~1"=="-check" (
    echo OK "%GAME%"
    exit /b 0
)
start "Frontier" /D "%~dp0Saved\Preview" "%UE%" "%GAME%" -game -windowed -ResX=1280 -ResY=720 -dx11 -NoSplash -NoPython
exit /b %errorlevel%
:failed
if /I not "%~1"=="-check" pause
exit /b 1
