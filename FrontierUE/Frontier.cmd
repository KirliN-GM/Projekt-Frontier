@echo off
setlocal
set "EDITOR=%USERPROFILE%\Epic Games\UE_5.9\Engine\Binaries\Win64\UnrealEditor.exe"
set "GAME=%~dp0Frontier.uproject"
if not exist "%EDITOR%" (
    echo Nie znaleziono edytora "%EDITOR%".
    goto failed
)
for %%F in ("Frontier.uproject" "Binaries\Win64\UnrealEditor-Frontier.dll" "Content\Maps\RedArsenal.umap" "Content\Maps\MapOne.umap" "Content\FrontierData\Campaign.json" "Content\FrontierData\Creatures.bin" "Content\FrontierData\Kestrel.bin" "Content\Frontier\Textures\ColonyStone.uasset" "Content\Frontier\Textures\RoleHangars.uasset" "Content\Frontier\Surfaces\M_ColonyDetail.uasset" "Content\Frontier\Surfaces\M_DeckDetail.uasset" "Content\Frontier\Surfaces\M_Roster.uasset" "Content\Frontier\Surfaces\M_FieldPlate.uasset" "Content\Frontier\Surfaces\M_FieldWeapon.uasset" "Content\FrontierData\CreatureCards.bin" "Content\FrontierData\ColonyRoutes.bin" "Content\FrontierData\Colony02.bin" "Content\FrontierData\Colony03.bin" "Content\FrontierData\Colony04.bin" "Content\FrontierData\Colony05.bin" "Content\FrontierData\Colony06.bin" "Content\FrontierData\Colony07.bin" "Content\FrontierData\Colony08.bin" "Content\FrontierData\Colony09.bin" "Content\FrontierData\Colony10.bin" "Content\FrontierData\Colony11.bin" "Content\FrontierData\Colony12.bin" "Content\FrontierData\Colony13.bin" "Content\FrontierData\Colony14.bin" "Content\FrontierData\Colony15.bin") do (
    if not exist "%~dp0%%~F" (
        echo Brak pliku %%~F. Sprawdz projekt i skompiluj FrontierEditor przez Tools\Build.ps1.
        goto failed
    )
)
for %%N in (01 02 03 04 05 06 07 08 09 10 11 12 13 14 15 16) do (
    if not exist "%~dp0Content\FrontierData\RadioEN%%N.bin" (
        echo Brak banku radiowego RadioEN%%N.bin.
        goto failed
    )
)
if /I "%~1"=="-check" (
    echo OK "%GAME%" /Game/Maps/RedArsenal
    exit /b 0
)
rem Prepare generated material packages only for a user-requested editor or game launch.
rem The existing -check path above is read-only and never starts the editor.
powershell.exe -NoProfile -NonInteractive -File "%~dp0Tools\BuildRelief.ps1"
if errorlevel 1 (
    echo Nie udalo sie przygotowac materialow. Sprawdz wersje FrontierEditor i log w Saved\Relief.
    echo Gra uruchomi sie z dostepnymi materialami.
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
