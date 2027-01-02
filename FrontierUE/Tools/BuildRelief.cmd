@echo off
setlocal EnableExtensions DisableDelayedExpansion
rem Windows may prohibit PowerShell scripts. Run the native editor commandlet
rem only when a game launch or cook actually needs the generated packages.
set "materials=Receiver Actuator Chitin Alloy Vehicle Armour Deck Dry Frost Orbital Ground Dock DockFloor Ship Pathfinder Vanguard Lifeline Relay Bulwark Breacher"
set "tiles=Machined Woven Shale Carapace Deck Ice"
if /I "%~1"=="-list" (
    for %%N in (%materials%) do echo M_PF_%%N.uasset
    for %%N in (%tiles%) do echo T_PF_%%N.uasset
    exit /b 0
)
for %%R in ("%~dp0..") do set "root=%%~fR"
set "assets=%root%\Content\Frontier\Surfaces\Relief"
call :check
if not errorlevel 1 (
    echo Frontier surface packages present ^(26/26^).
    exit /b 0
)
if /I "%~1"=="-verify" exit /b 1
if /I not "%~1"=="-make" exit /b 2
set "ue=%~2"
if not defined ue set "ue=%USERPROFILE%\Epic Games\UE_5.9"
set "editorCmd=%ue%\Engine\Binaries\Win64\UnrealEditor-Cmd.exe"
set "cache=%root%\Saved\Relief"
set "log=%cache%\Relief-%RANDOM%-%RANDOM%.log"
for %%F in ("%editorCmd%" "%root%\Frontier.uproject" "%root%\Binaries\Win64\UnrealEditor-Frontier.dll" "%~dp0Relief.py") do (
    if not exist "%%~fF" (
        echo Missing "%%~fF". Compile FrontierEditor first.
        exit /b 1
    )
)
if not exist "%cache%\" mkdir "%cache%"
if not exist "%cache%\" exit /b 1
if exist "%log%" exit /b 1
echo Frontier relief log "%log%"
pushd "%root%" || exit /b 1
"%editorCmd%" "%root%\Frontier.uproject" -run=pythonscript -script="%~dp0Relief.py" -FrontierBakeRelief ^
 -AllowCommandletRendering -RenderOffscreen -dx11 -unattended -nosound -NoP4 -NoLiveCoding -NoSplash -NoEpicPortal -forcelogflush ^
 -NoOnlineSubsystem -NoCrashDialog -NoNetwork -NoEOS -NoAnalytics -NoSendAnalytics ^
 -NoCrashReportClient -NoCrashReports -NoSourceControl -NoTurnkey -NoSharedDDC ^
 -NoZenAutoLaunch -NoZen -NoZenService -DDC=^(EnginePak=InstalledEnginePak,Local^) ^
 -ini:Engine:[HTTP]:bEnableHttp=False,[HTTP]:bUseNullHttp=True ^
 -DisablePlugins=Bridge,Fab,EOSShared,EOSOverlayInputProvider,OnlineServicesEOS,OnlineServicesEOSGS,OnlineServicesEpicCommon,OnlineSubsystemEOS,SocketSubsystemEOS,EOSVoiceChat,EditorTelemetry,RuntimeTelemetry,StudioTelemetry,HttpInsights,AIAssistant,LauncherChunkInstaller,ModelContextProtocol ^
 -abslog="%log%"
set "result=%errorlevel%"
popd
if not "%result%"=="0" exit /b 1
if not exist "%log%" exit /b 1
findstr /L /C:"FRONTIER_RELIEF baked 6 maps at 2048" "%log%" >nul || exit /b 1
findstr /L /C:"FRONTIER_RELIEF PASS maps=6 materials=20" "%log%" >nul || exit /b 1
call :check
if errorlevel 1 exit /b 1
echo Frontier material preparation complete ^(6 textures, 20 materials^).
exit /b 0

:check
for %%N in (%materials%) do (
    if not exist "%assets%\M_PF_%%N.uasset" exit /b 1
    for %%F in ("%assets%\M_PF_%%N.uasset") do if %%~zF LSS 256 exit /b 1
)
for %%N in (%tiles%) do (
    if not exist "%assets%\T_PF_%%N.uasset" exit /b 1
    for %%F in ("%assets%\T_PF_%%N.uasset") do if %%~zF LSS 256 exit /b 1
)
exit /b 0
