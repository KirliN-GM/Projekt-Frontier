# Mobile preview in UnrealEditor -game. Isolate input, career and caches. No installed game.
[CmdletBinding()]
param([string]$Engine="$env:USERPROFILE\Epic Games\UE_5.9\Engine",[string]$Output,[ValidateRange(640,3840)][int]$Width=1800,
      [ValidateRange(360,2160)][int]$Height=810,[switch]$Inset,[switch]$Slate,[switch]$Career,
      [ValidateSet('Deck','Ship','Crew','Private','Modes','Nick')][string]$Scenario='Deck',[switch]$LinkTouch)
$ErrorActionPreference='Stop'
if($Career -and $Scenario -ne 'Deck'){ throw 'Use Career only with Deck' }
if($LinkTouch -and $Scenario -ne 'Modes'){ throw 'Use LinkTouch only with Modes (local UX, no connection)' }
if($Scenario -eq 'Nick' -and !$Slate){throw 'Use -Slate for the nickname scenario'}
$root=Split-Path -Parent $PSScriptRoot
if (!$Output){ $Output=Join-Path $root 'Saved\WindowsQA\B7Touch' }
$Output=$ExecutionContext.SessionState.Path.GetUnresolvedProviderPathFromPSPath($Output)
$dir=Join-Path $Output ("{0}x{1}-{2}" -f $Width,$Height,[guid]::NewGuid().ToString('N').Substring(0,8))
[void][IO.Directory]::CreateDirectory($dir)
$exe=Join-Path (Resolve-Path $Engine) 'Binaries\Win64\UnrealEditor-Cmd.exe'
$log=Join-Path $dir 'Touch.log'
$flags=@(('"'+$root+'\Frontier.uproject"'),'/Game/Maps/RedArsenal','-game','-Multiprocess','-NoTurnkey',
    '-NoAutoSDK','-NoZen','-NoRemoteShaderCompile','-NoUBA','-NoXGE','-NoSharedDDC','-NoDependsGathering','-corelimit=4',
    '-ini:Engine:[DevOptions.Shaders]:bAllowAsynchronousShaderCompiling=False','-DDC=(EnginePak=InstalledEnginePak,Local)',
    '-FrontierMenuTest','-DeckFlow','-FrontierMobileQA','-FrontierTouchAudit',
    '-UseFixedTimeStep','-fps=30','-seconds=110','-dx11','-windowed','-RenderOffscreen',"-ResX=$Width","-ResY=$Height",
    '-unattended','-nosplash','-NoLoadingScreen','-NoVSync','-NoP4','-NoCrashDialog','-NoCrashReportClient',
    '-AudioMixer','-MuteAudio','-NoOnlineSubsystem','-NoNetwork','-NoEOS','-NoAnalytics','-NoEpicPortal',
    '-NoSendAnalytics','-NoScreenMessages','-NoLogTimes','-forcelogflush',
    '-DisablePlugins=RuntimeTelemetry,StudioTelemetry,EditorTelemetry,HttpInsights,OnlineSubsystemEOS,EOSShared,EOSVoiceChat,ModelContextProtocol,AIAssistant,LauncherChunkInstaller,Sentry',
    '-ini:Engine:[HTTP]:bEnableHttp=False,[HTTP]:bUseNullHttp=True,[/Script/Engine.Engine]:MediumFontName=/Engine/EngineFonts/Roboto.Roboto,[/Script/Engine.Engine]:SmallFontName=/Engine/EngineFonts/Roboto.Roboto',
    ('-UserDir="'+$dir+'"'),('-abslog="'+$log+'"'))
if($Inset){$flags+='-FrontierTouchInset'}
if($Slate){$flags+='-FrontierTouchSlate'}
if($Career){$flags+='-FrontierTouchCareer'}
if($Scenario -ne 'Deck'){ $flags+="-FrontierTouch$Scenario" }
if($LinkTouch){ $flags+='-FrontierLinkTouch' }
"LOG=$log"
$OldTemp=$env:Temp; $OldTmp=$env:TMP
$oldCache=[Environment]::GetEnvironmentVariable('UE-LocalDataCachePath','Process')
try {
    [Environment]::SetEnvironmentVariable('UE-LocalDataCachePath',"$root\Saved\Cache",'Process')
    $env:Temp=$env:TMP=$dir
    if($Scenario -eq 'Nick'){
        $initial=$flags
        foreach($restart in 0,1){
            $log=Join-Path $dir "Nickname$restart.log"
            $flags=@($initial | Where-Object {$_ -notlike '-abslog=*'})+('-abslog="'+$log+'"')
            if($restart){$flags+='-FrontierNickRestart'}
            "NICK_LOG=$log"
            $run=Start-Process -FilePath $exe -WorkingDirectory (Split-Path -Parent $exe) -ArgumentList $flags -WindowStyle Hidden -PassThru
            if(!$run.WaitForExit(540000)){ $run.Kill(); throw "Timed out: $log" }
            $body=[IO.File]::ReadAllText($log)
            Select-String -Path $log -Pattern 'FRONTIER_TOUCH' |ForEach-Object {$_.Line}
            if($run.ExitCode -ne 0 -or $body -match '(?im)^Log\w+: (Error|Fatal):|FRONTIER_TOUCH FAIL|Ensure condition failed|TravelFailure' -or
                !$body.Contains("FRONTIER_TOUCH NAME PASS restart=$restart owner=1 receipt=1 lobby=1")){
                throw "Nickname or account persistence failure. See $log"
            }
        }
        return
    }
    $run=Start-Process -FilePath $exe -WorkingDirectory (Split-Path -Parent $exe) -ArgumentList $flags -WindowStyle Hidden -PassThru
} finally {
    $env:Temp=$OldTemp; $env:TMP=$OldTmp
    [Environment]::SetEnvironmentVariable('UE-LocalDataCachePath',$oldCache,'Process')
}
if(!$run.WaitForExit(300000)){ $run.Kill(); throw "Timed out: $log" }
$body=[IO.File]::ReadAllText($log)
Select-String -Path $log -Pattern 'FRONTIER_TOUCH' |ForEach-Object {$_.Line}
if ($Scenario -in 'Deck','Modes'){
    if ([regex]::Matches($body,'FRONTIER_TOUCH MODES PASS solo=20 locked=19 team=20 formats=3 swipes=4 ').Count -ne 1 -or
        !$body.Contains('FRONTIER_TOUCH team board map=21') -or
        ($Scenario -eq 'Modes' -and (!$body.Contains(' survival=19 retry=1 menu=1 slate=') -or
            !$body.Contains('FRONTIER_TOUCH survival result action=2 probes=18') -or
            !$body.Contains('FRONTIER_TOUCH survival result action=1 probes=18')))) {
        throw "Modes, carousel or Survival travel failed. See $log"
    }
}
if($Scenario -eq 'Ship' -and (!$body.Contains('FRONTIER_TOUCH EQUIP PASS armor=1 gun=1 repeats=1 writes=2') -or
    !$body.Contains('FRONTIER_TOUCH TRAVEL PASS map=2 weapon=1 armor=1 receipts=1'))){
    throw "Chest equipping or repeat touch failed. See $log"
}
if ($Scenario -eq 'Crew' -and !$body.Contains('FRONTIER_TOUCH team board map=4')){
    throw "Wrong co-op map. See $log"
}
if ($Scenario -eq 'Private'){
    if($run.ExitCode -ne 0 -or $body -match '(?im)^Log\w+: (Error|Fatal):|FRONTIER_TOUCH FAIL|Ensure condition failed|TravelFailure' -or
        !$body.Contains('FRONTIER_TOUCH joined private room') -or
        $body -notmatch ('FRONTIER_TOUCH exit-confirm taps=\d+ probes=\d+ errors=0 slate='+[int]$Slate.IsPresent) -or
        $body -notmatch 'RequestExit\(0, UGameEngine::HandleExitCommand\)') {
        throw "Private lobby or clean exit failed. See $log"
    }
    return
}
if($run.ExitCode -ne 0 -or $body -match '(?im)^Log\w+: (Error|Fatal):|FRONTIER_TOUCH FAIL|Ensure condition failed|TravelFailure' -or
    !$body.Contains("FRONTIER_TOUCH PASS raw=${Width}x${Height} inset=$([int]$Inset.IsPresent) ") -or
    ($Slate -and $Scenario -eq 'Deck' -and !$body.Contains('FRONTIER_TOUCH nickname PASS invalid=2 accepted=1 lobby=1')) -or
    !$body.Contains("slate=$([int]$Slate.IsPresent) dialogButtons=$(9*[int]($Slate.IsPresent -and $Scenario -eq 'Deck')) career=$([int]$Career.IsPresent)")){
    throw "Touch checks failed. See $log"
}
