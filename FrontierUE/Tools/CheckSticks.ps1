# Renders both virtual sticks and tests combat controls. Run after Build.ps1 on Windows with a GPU.
[CmdletBinding()]
param(
    [ValidateSet("RedArsenal","MapOne")][string] $Map = "RedArsenal",
    [string] $UnrealRoot = "$env:USERPROFILE\Epic Games\UE_5.9",
    [ValidateRange(640,3840)][int] $Width = 1280,
    [ValidateRange(360,2160)][int] $Height = 720
)
$ErrorActionPreference = 'Stop'
$root = Split-Path -Parent $PSScriptRoot
$log = Join-Path $root "Saved\Sticks-$Map.log"
$editor = Join-Path $UnrealRoot 'Engine\Binaries\Win64\UnrealEditor.exe'
if (!(Test-Path -LiteralPath "$root\Binaries\Win64\UnrealEditor-Frontier.dll")) { throw 'Compile FrontierEditor first.' }
[void][System.IO.Directory]::CreateDirectory("$root\Saved")
$flags = @(
    ('"' + $root + '\Frontier.uproject"'), ("/Game/Maps/" + $Map + "?Launch"), '-game', '-FrontierStickTest','-FrontierMenuTest',
    '-benchmark', '-fps=30', '-seconds=12', '-RenderOffscreen', '-windowed', "-ResX=$Width", "-ResY=$Height",
    '-dx11','-noraytracing','-NoLoadingScreen','-NoPython','-NoLiveCoding','-NoSound','-NoP4','-unattended',
    '-nosplash','-nopause','-NoCrashDialog','-NoZenAutoLaunch','-DDC-ForceMemoryCache','-NoAssetRegistryCache',
    '-NoEditorDomain','-NoAnalytics',
    '-ini:Engine:[HTTP]:bEnableHttp=False,[HTTP]:bUseNullHttp=True',
    '-DisablePlugins=Fab,EOSShared,MetaHumanSDK,EOSOverlayInputProvider,OnlineServicesEOS,OnlineServicesEOSGS,OnlineServicesEpicCommon,OnlineSubsystemEOS,SocketSubsystemEOS,EOSVoiceChat,EditorTelemetry,RuntimeTelemetry,StudioTelemetry,HttpInsights,AIAssistant,Bridge,LauncherChunkInstaller',
    '-NoNetwork','-NoEOS','-NoSendAnalytics','-NoEpicPortal','-NoOnlineSubsystem','-NoSourceControl','-NoCrashReportClient',
    '-NoRemoteShaderCompile','-NoSharedDDC','-NoXGE','-NoUBA','-NoAutoSDK',
    '-NoTurnkey','-Multiprocess','-NoLogTimes','-forcelogflush','-corelimit=4','-NoScreenMessages',
    '-DDC=(EnginePak=InstalledEnginePak,Local)', ('-abslog="' + $log + '"'),
    '-ini:EditorPerProjectUserSettings:[/Script/ModelContextProtocol.ModelContextProtocolSettings]:bAutoStartServer=False',
    '-ini:Engine:[DevOptions.Shaders]:bAllowAsynchronousShaderCompiling=False'
)
$cache = [Environment]::GetEnvironmentVariable('UE-LocalDataCachePath','Process')
try {
    [Environment]::SetEnvironmentVariable('UE-LocalDataCachePath',"$root\Saved\Cache",'Process')
    $started = Get-Date
    $process = Start-Process -FilePath $editor -ArgumentList $flags -WindowStyle Hidden -PassThru
    if (!$process.WaitForExit(240000)) {
        $process.Kill()
        throw "Joystick test timed out. See $log"
    }
    if ($process.ExitCode -ne 0) { throw "Joystick process failed with $($process.ExitCode). See $log" }
    $report = [IO.File]::ReadAllText($log)
    if ($report -notmatch 'FRONTIER_STICKS PASS' -or
        $report -match '(?m)^Log\w+: Error: |Fatal error:|Ensure condition failed|TravelFailure|FRONTIER_STICKS FAIL') {
        throw "Joystick input failed. See $log"
    }
    $shots = @(Get-ChildItem -LiteralPath "$root\Saved\Screenshots\WindowsEditor" -Filter 'ScreenShot*.png' -File |
        Where-Object { $_.LastWriteTime -ge $started -and $_.Length -gt 0 } | Sort-Object Name)
    if ($shots.Count -ne 9) { throw "Expected 9 screenshots, got $($shots.Count). See $log" }
    Write-Output "PASS Frontier sticks $Map $Width x $Height"
    $shots | ForEach-Object { Write-Output $_.FullName }
} finally {
    [Environment]::SetEnvironmentVariable('UE-LocalDataCachePath',$cache,'Process')
}
