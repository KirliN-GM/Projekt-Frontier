@echo off
setlocal
set "EDITOR=%USERPROFILE%\Epic Games\UE_5.9\Engine\Binaries\Win64\UnrealEditor.exe"
set "GAME=%~dp0Frontier.uproject"
if not exist "%EDITOR%" (
    echo Nie znaleziono edytora "%EDITOR%".
    goto failed
)
for %%F in ("Frontier.uproject" "Binaries\Win64\UnrealEditor-Frontier.dll" "Content\Maps\RedArsenal.umap" "Content\Maps\MapOne.umap") do (
    if not exist "%~dp0%%~F" (
        echo Brak pliku %%~F. Sprawdz projekt i skompiluj FrontierEditor przez Tools\Build.ps1.
        goto failed
    )
)
if /I "%~1"=="-check" (
    echo OK "%GAME%" /Game/Maps/RedArsenal
    exit /b 0
)
if /I "%~1"=="-editor" (
    start "Frontier" /D "%~dp0." "%EDITOR%" "%GAME%" /Game/Maps/RedArsenal -dx11 -NoLiveCoding
) else (
    start "Frontier" /D "%~dp0." "%EDITOR%" "%GAME%" /Game/Maps/RedArsenal -game -windowed -ResX=1280 -ResY=720 -dx11 -NoSplash -NoPython -NoLiveCoding -ini:Engine:[DevOptions.Shaders]:bAllowAsynchronousShaderCompiling=False
)
exit /b %errorlevel%
:failed
if /I not "%~1"=="-check" pause
exit /b 1
