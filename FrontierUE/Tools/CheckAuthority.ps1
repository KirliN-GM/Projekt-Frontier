# Windows Development only. Each run has its own game profile, no account or HTTP.
[CmdletBinding()]
param(
    [string]$Package,
    [string]$Output,
    [ValidateSet('Combat','Audio','Suite')][string]$Mode='Combat',
    [ValidateRange(1,21)][ValidateScript({$_ -ne 16})][int[]]$Maps=(1..15)+(17..21),
    [ValidateRange(0,5)][int[]]$Pilots=(0..5),
    [ValidateRange(0,3)][int]$Seats=3,
    [ValidateRange(15,144)][int]$Hz=30
)
$ErrorActionPreference='Stop'
$root=Split-Path -Parent $PSScriptRoot
if (!$Package) {$Package=Join-Path $root 'Builds\Windows'}
if (!$Output) {$Output=Join-Path $root 'Saved\WindowsQA\Coop\Authority'}
$Package=$ExecutionContext.SessionState.Path.GetUnresolvedProviderPathFromPSPath($Package)
$Output=$ExecutionContext.SessionState.Path.GetUnresolvedProviderPathFromPSPath($Output)
$exe=Join-Path $Package 'Frontier\Binaries\Win64\Frontier.exe'
if (!(Test-Path -LiteralPath $exe -PathType Leaf)) {throw "Missing $exe"}
$common=@('-unattended','-nosplash','-NoP4','-NoCrashDialog','-NoLoadingScreen','-NoCrashReportClient',
    '-NoOnlineSubsystem','-NoEOS','-NoNetwork','-NoAnalytics','-NoEpicPortal','-NoSendAnalytics',
    '-NoScreenMessages','-NoLogTimes','-forcelogflush','-FrontierVerify','-NoVSync',
    '-DisablePlugins=RuntimeTelemetry,StudioTelemetry,EditorTelemetry,HttpInsights,OnlineSubsystemEOS,EOSShared,EOSVoiceChat,ModelContextProtocol',
    '-ini:Engine:[HTTP]:bEnableHttp=False,[HTTP]:bUseNullHttp=True','-ResX=640','-ResY=360')
function Invoke-FrontierAuthorityCase([string]$Label,[string[]]$Options,[string[]]$Expected) {
    $out=Join-Path $Output $Label
    [void][IO.Directory]::CreateDirectory($out)
    $log=Join-Path $out 'Test.log'
    $flags=$Options+$common+@(('-UserDir="'+$out+'"'),('-abslog="'+$log+'"'))
    $begin=[DateTime]::UtcNow
    $run=Start-Process -FilePath $exe -WorkingDirectory (Split-Path -Parent $exe) -ArgumentList $flags -WindowStyle Hidden -PassThru
    if (!$run.WaitForExit(180000)) { $run.Kill(); $run.WaitForExit(); throw "Timeout $Label. Check $log" }
    if ($run.ExitCode -ne 0 -or !(Test-Path -LiteralPath $log -PathType Leaf) -or
        (Get-Item -LiteralPath $log).LastWriteTimeUtc -lt $begin) {throw "$Label failed or stale log, exit $($run.ExitCode). Check $log"}
    $body=[IO.File]::ReadAllText($log)
    $problem=[regex]::Match($body,'(?im)^Log\w+: (?:Error|Fatal):.*|Fatal error:|Ensure condition failed|TravelFailure|FRONTIER_\w+ FAIL\b.*|Result=\{Fail|Failed to compile Material|Failed to find shader')
    if ($problem.Success) {throw "Failure $($problem.Value) in $log"}
    foreach ($pattern in $Expected) {
        if ([regex]::Matches($body,$pattern).Count -ne 1) {throw "Expected once $pattern in $log"}
    }
    if ($Mode -eq 'Suite') {
        $success=[regex]::Matches($body,'Result=\{Success\} Name=\{([^}]+)\}')
        # UE labels a skipped import as a success. Count only executed tests.
        $skip=[regex]::Matches($body,'(?im)^LogAutomationController: SKIPPED: No explicit FrontierImportCopy file').Count
        $names=@($success|ForEach-Object {$_.Groups[1].Value}|Sort-Object -Unique)
        if ($names.Count -lt 36 -or $names.Count -ne $success.Count -or
            [regex]::Matches($body,'(?im)^LogAutomationController: SKIPPED:').Count -ne $skip -or
            $skip -gt 1) {throw "Incomplete automation suite. Check $log"}
        Write-Output "PASS $Label $($names.Count-$skip) executed automation tests ($skip optional import skipped)"
    } else {
        $proof=[regex]::Match($body,'FRONTIER_(?:AUTHORITY|AUDIO) PASS [^\r\n]+')
        Write-Output "PASS $Label $($proof.Value)"
    }
}
if ($Mode -eq 'Suite') {
    Invoke-FrontierAuthorityCase 'Suite' @('/Game/Maps/RedArsenal?Launch','-dx11','-windowed','-RenderOffscreen','-benchmark','-fps=30','-NoSound',
        '-FrontierMobileQA','-ExecCmds="Automation RunTests Frontier.Data+Frontier.Audio;Quit"','-TestExit="Automation Test Queue Empty"') @(
        'FRONTIER_GUNBANK models=89 clips=267 distinct=267 rates=3',
        'Result=\{Success\} Name=\{CareerRecovery\}','Result=\{Success\} Name=\{CareerLedger\}',
        'FRONTIER_LEDGER PASS cases=360 maps=20 roles=6 sizes=3',
        'FRONTIER_MODE_RECOVERY PASS solo=1 stages=3 write_faults=5',
        'Result=\{Success\} Name=\{SoloProgress\}','Result=\{Success\} Name=\{SurvivalLoot\}',
        'FRONTIER_SOLO_PROGRESS PASS maps=20 measured=40 reloads=20 legacy=1 rollback=1',
        'FRONTIER_SURVIVAL_LOOT PASS classes=6 stages=24 reloads=6 replay=1 rollback=1',
        'Result=\{Success\} Name=\{WeaponClock\}','Result=\{Success\} Name=\{GunReports\}',
        'Result=\{Success\} Name=\{ProjectileSweep\}','Result=\{Success\} Name=\{AbilityClock\}')
    return
}
if ($Mode -eq 'Audio') {
    foreach ($id in $Pilots) {
        Invoke-FrontierAuthorityCase "Audio-$id" @("/Game/Maps/RedArsenal?Pilot=$($id)?Mission=4?Launch",'-dx11','-windowed','-RenderOffscreen',
            '-UseFixedTimeStep','-fps=30','-MuteAudio','-AudioMixer','-FrontierAudioTest','-seconds=18') @(
            'FRONTIER_REPORTS weapons=89 takes=267',"FRONTIER_AUDIO PASS role=$id played=6 peakBuffers=[1-9]\d*")
    }
    return
}
foreach ($map in $Maps) {
    $level=if ($map -eq 1) {'MapOne'} else {'RedArsenal'}
    foreach ($id in $Pilots) {
        $options=@("/Game/Maps/$($level)?Pilot=$($id)?Mission=$($map)?Launch",'-nullrhi','-FrontierHeadless',
            '-FrontierAuthorityTest','-NoSound','-benchmark',"-fps=$Hz",'-seconds=10')
        if ($Seats) {$options+="-FrontierCoopTest=$Seats"}
        Invoke-FrontierAuthorityCase "Authority-$map-$id-$Seats-$Hz" $options @(
            "FRONTIER_HEADLESS detached map=$map controllers=0 players=0",
            "FRONTIER_AUTHORITY PASS map=$map role=$id seats=$Seats checks=4[56] flood=128 rates=4 rounds=[1-9]\d*",
            "FRONTIER_HIT PASS map=$map role=$id ship=[01]",
            "FRONTIER_BLAST PASS map=$map cases=4 radius=770/920 damage=500 pilot=1 enemy=1 link=1 chain=0",
            "FRONTIER_SUPPORT PASS role=$id guests=$([Math]::Max(0,$Seats-1)) kits=3")
    }
}
