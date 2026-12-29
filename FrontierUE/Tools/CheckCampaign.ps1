# UE integration tests, run after Build.ps1. Normal smoke mode uses held keys.
# -Traversal exercises the mission state machine with assisted travel, puzzle
# completion and accelerated damage. -Route uses the character motor, physical
# collision and real weapons. The bot auto-aims, uses the single-step terminal
# hint repeatedly and retries from the game's normal spawn only after dying.
[CmdletBinding()]
param([string] $UnrealRoot = "$env:USERPROFILE\Epic Games\UE_5.9", [int[]] $Maps = (1..15)+(17..21), [switch] $Traversal, [switch] $Combat,
    [switch] $Route, [ValidateRange(0,5)][int] $Class)
# -Combat only assists reaching the arena. From the checkpoint onward aim and
# steering are automated, firing and damage use the real weapon and attack code.
if ($Combat) { $Traversal=$true }
if ($Route -and $Traversal) {throw 'Use -Route without -Traversal or -Combat. The latter use assisted travel.'}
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

$cache=[Environment]::GetEnvironmentVariable('UE-LocalDataCachePath','Process')
[Environment]::SetEnvironmentVariable('UE-LocalDataCachePath',"$root\Saved\Cache",'Process')
try {
$failed=@()
foreach ($id in $Maps) {
    if($id -lt 1 -or $id -gt 21){throw 'Map outside campaign'}
    $hostLevel=if($id -eq 1){'MapOne'}else{'RedArsenal'}
    $pilot=if ($PSBoundParameters.ContainsKey('Class')) {$Class} else {($id-1)%6}
    $url="/Game/Maps/${hostLevel}?Pilot=${pilot}?Mission=${id}?Launch"
    $kind=if ($Route){'Route'}elseif ($Combat){'Fight'}elseif($Traversal){'Traverse'}else{'Mission'}
    $log="$root\Saved\$kind-$id.log"
    $started=Get-Date
    $argsQA=if ($Traversal){@('-FrontierTraverse','-seconds=50')}else{@('-seconds=6','-ExecCmds=Input.+key W,Input.+key SpaceBar,Input.+key C')}
    if ($Combat){$argsQA=@('-FrontierTraverse','-FrontierCombat','-seconds=630')}
    if ($Route){$argsQA=@('-FrontierRoute','-FrontierFlightTest','-FrontierCombat','-seconds=1800')}
    & $editor $project $url @flags @argsQA '-benchmark' '-fps=30' "-abslog=$log" *> "$root\Saved\$kind-$id.txt"
    $code=$LASTEXITCODE
    if (!(Test-Path -LiteralPath $log) -or (Get-Item -LiteralPath $log).LastWriteTime -lt $started) {
        $failed+=$id
        Write-Output "FAIL $id no current log"
        continue
    }
    $report = [IO.File]::ReadAllText($log)
    $success=$report.Contains("FRONTIER_PILOT map=$id class=$pilot ") -and ($report -notmatch '(?m)^Log\w+: Error: |Fatal error:|Ensure condition failed|TravelFailure|FRONTIER_CREATURE missing')
    $success=$success -and $report.Contains('FRONTIER_CREATURE rigs=48 frames=51')
    if ($Route){
        $pass=[regex]::Match($report,"FRONTIER_ROUTE PASS map=$id role=$pilot frame=(\d+) deaths=(\d+) sectors=(\d+) jobs=(\d+) deck=(\d+) distance_m=([0-9.]+) max_step_cm=([0-9.]+) plans=(\d+)")
        $retries=[regex]::Matches($report,"FRONTIER_ROUTE respawn map=$id count=").Count
        $success=$success -and $pass.Success -and ($retries -eq [int]$pass.Groups[2].Value)
        if ($report.Contains('FRONTIER_TRAVERSE') -or $report.Contains('-FrontierTraverse')) { $success=$false }
        foreach ($needle in @("FRONTIER_FLIGHT END map=$id pickup=0 skipped=0","FRONTIER_ROUTE arena map=$id ","FRONTIER_FLIGHT END map=$id pickup=1 skipped=0")) {
            if ([regex]::Matches($report,$needle).Count -ne 1) { $success=$false; Write-Output "Expected once: $needle" }
        }
        if ($success) {Write-Output $pass.Value}
        else { ($report -split '\r?\n')|Where-Object {$_ -match 'FRONTIER_ROUTE|LogTemp: Error:'} |Select-Object -Last 4 }
    }
    elseif ($Traversal){
        foreach ($needle in @("FRONTIER_TRAVERSE PASS map=$id ","FRONTIER_FLIGHT END map=$id pickup=0","FRONTIER_FLIGHT END map=$id pickup=1")) {
            if (!$report.Contains($needle)) { $success=$false; Write-Output "Missing $needle" }
        }
        if ([regex]::Matches($report,"FRONTIER_FLIGHT END map=$id pickup=").Count -ne 2) { $success=$false }
        if ($Combat) {
            $pass=[regex]::Match($report,"FRONTIER_COMBAT PASS map=$id role=$pilot frame=(\d+) deaths=(\d+)")
            $retries=[regex]::Matches($report,"FRONTIER_COMBAT recovered map=$id count=").Count
            $success=$success -and $pass.Success -and ($retries -eq [int]$pass.Groups[2].Value)
            if ($pass.Success) {Write-Output $pass.Value}
        }
        elseif ($id -ne 1) { $success=$success -and $report.Contains("FRONTIER_RETRY PASS map=$id") }
    }
    else {$success=$success -and $report.Contains("FRONTIER_FRAME n=120 map=$id role=$pilot ") -and $report.Contains("FRONTIER_POWER class=$pilot ")}
    if ($code -or !$success){$failed+=$id; Write-Output "FAIL $id exit=$code"}
    else {
        if ($Route) {
            # The engine writes PASS before take-off and shutdown. Store the
            # verifier's successful exit check separately after the process ends.
            Add-Content -LiteralPath "$root\Saved\$kind-$id.txt" -Value "QA EXIT=0 $($pass.Value)"
        }
        Write-Output "PASS map=$id pilot=$pilot"
    }
}
if($failed.Count){throw ("Campaign QA failed: "+($failed -join ','))}
} finally {
    [Environment]::SetEnvironmentVariable('UE-LocalDataCachePath',$cache,'Process')
}
