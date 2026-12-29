# Native C++ integration tests, run after Build.ps1. No Unity or content-only fallback.
[CmdletBinding()]
param([string] $UnrealRoot = "$env:USERPROFILE\Epic Games\UE_5.9", [switch] $DataOnly)
$ErrorActionPreference = 'Stop'
$root = Split-Path -Parent $PSScriptRoot
$project = Join-Path $root 'Frontier.uproject'
$editor = Join-Path $UnrealRoot 'Engine\Binaries\Win64\UnrealEditor-Cmd.exe'
$flags = @('-game','-FrontierVerify','-unattended','-NoP4','-nullrhi','-NoSound','-NoPython','-NoLoadingScreen',
    '-NoLiveCoding','-NoCrashDialog','-NoZenAutoLaunch','-Multiprocess','-DDC=(Local)','-NoAssetRegistryCache',
    '-NoEditorDomain','-NoAnalytics',
    '-ini:Engine:[HTTP]:bEnableHttp=False,[HTTP]:bUseNullHttp=True',
    '-DisablePlugins=Fab,EOSShared,MetaHumanSDK,EOSOverlayInputProvider,OnlineServicesEOS,OnlineServicesEOSGS,OnlineServicesEpicCommon,OnlineSubsystemEOS,SocketSubsystemEOS,EOSVoiceChat,EditorTelemetry,RuntimeTelemetry,StudioTelemetry,HttpInsights,AIAssistant,Bridge,LauncherChunkInstaller',
    '-NoNetwork','-NoEOS','-NoSendAnalytics','-NoEpicPortal','-NoOnlineSubsystem','-NoSourceControl','-NoCrashReportClient',
    '-NoCompileShaders','-NoShaderWorker','-NoLogTimes','-NoAsyncLoadingThread',
    '-ini:EditorPerProjectUserSettings:[/Script/ModelContextProtocol.ModelContextProtocolSettings]:bAutoStartServer=False')
if (!(Test-Path -LiteralPath "$root\Binaries\Win64\UnrealEditor-Frontier.dll")) { throw 'Compile FrontierEditor first.' }
function Invoke-FrontierCase([string]$Case, [string]$Map, [string]$Commands, [string[]]$Checks) {
    $log = "$root\Saved\QA-$Case.log"
    $timing = if ($Case -in 'Data','Radio') { @('-TestExit=Automation Test Queue Empty') } else { @('-benchmark','-fps=30','-seconds=8') }
    & $editor $project $Map @flags @timing "-ExecCmds=$Commands" "-abslog=$log" *> "$root\Saved\QA-$Case.txt"
    if ($LASTEXITCODE) {throw "$Case failed with $LASTEXITCODE. See $log"}
    $report = [IO.File]::ReadAllText($log)
    if ($report -match '(?m)^Log\w+: Error: |Fatal error:|Ensure condition failed|TravelFailure') { throw "Engine error in $log" }
    foreach ($pattern in @("Game class is 'FrontierMode'") + $Checks) {
        if ($report -notmatch $pattern) {throw "$Case missing $pattern in $log"}
    }
    if ($Case -eq 'Switch' -and [regex]::Matches($report,'FRONTIER_PILOT map=').Count -ne 2) {
        throw 'Holding M must trigger exactly one transfer'
    }
    Write-Output "PASS $Case"
}
$cache = [Environment]::GetEnvironmentVariable('UE-LocalDataCachePath','Process')
try {
    [Environment]::SetEnvironmentVariable('UE-LocalDataCachePath',"$root\Saved\Cache",'Process')
    $map = '/Game/Maps/RedArsenal'
    Invoke-FrontierCase Data $map 'Automation RunTests Frontier.Data;Quit' @(
        'Result=\{Success\} Name=\{AmmoVisuals\}',
        'Result=\{Success\} Name=\{FirstPersonGrips\}',
        'Result=\{Success\} Name=\{SquadRules\}',
        'Result=\{Success\} Name=\{PilotRig\}', 'Result=\{Success\} Name=\{Patrol\}', 'Result=\{Success\} Name=\{Range\}',
        'Result=\{Success\} Name=\{MenuSave\}', 'Result=\{Success\} Name=\{Career\}',
        'Result=\{Success\} Name=\{TwinSticks\}', 'Result=\{Success\} Name=\{Settlement\}',
        'Result=\{Success\} Name=\{Workshop\}', 'Result=\{Success\} Name=\{Builds\}', 'Result=\{Success\} Name=\{Radio\}',
        'Result=\{Success\} Name=\{UnitySnapshot\}', 'Result=\{Success\} Name=\{Stash\}',
        'Result=\{Success\} Name=\{CampaignAndArsenal\}', 'Result=\{Success\} Name=\{CommandantGeometry\}')
    Invoke-FrontierCase Radio $map 'Automation RunTests Frontier.Audio.English;Quit' @(
        'Result=\{Success\} Name=\{English\}')
    if ($DataOnly) { return }
    Invoke-FrontierCase Arena ($map+'?Mission=16') 'Input.+key B,Input.+key W,Input.+key SpaceBar,Input.+key C' @(
        'FRONTIER_COMMANDER parts=9 triangles=2260','FRONTIER_POWER class=4','ammo=0 reload=[1-4]',
        'FRONTIER_FRAME n=210 .*ammo=[1-9]\d reload=0.00','boss=27[0-6]\d\d\.\d+ active=1 life=1[0-6]\d')
    Invoke-FrontierCase Switch ($map+'?Pilot=3?Mission=21') 'Input.+key M' @(
        'FRONTIER_PILOT map=21 class=3', 'FRONTIER_FRAME n=120 map=1 role=3 x=1100.0')
    $keys = @('One','Two','Three','Four')
    foreach ($i in 0..3) {
        $key = $keys[$i]
        Invoke-FrontierCase "Class$i" $map "Input.+key $key,Input.+key C,Input.+key W" @(
            "FRONTIER_POWER class=$i", "FRONTIER_FRAME n=30 map=15 role=$i x=[1-9]\d{2,3}.*power=[1-9]")
    }
} finally {
    [Environment]::SetEnvironmentVariable('UE-LocalDataCachePath',$cache,'Process')
}
