# Mobile preview in UnrealEditor -game. Isolate input, career and caches. No installed game.
[CmdletBinding()]
param([string]$Engine="$env:USERPROFILE\Epic Games\UE_5.9\Engine",[string]$Output,[ValidateRange(640,3840)][int]$Width=1800,
      [ValidateRange(360,2160)][int]$Height=810,[switch]$Inset,[switch]$Slate,[switch]$Career,
      [ValidateSet('Deck','Ship','Crew','Private')][string]$Scenario='Deck')
$ErrorActionPreference='Stop'
$root=Split-Path -Parent $PSScriptRoot
if (!$Output){ $Output=Join-Path $root 'Saved\WindowsQA\B7Touch' }
$Output=$ExecutionContext.SessionState.Path.GetUnresolvedProviderPathFromPSPath($Output)
$dir=Join-Path $Output ("{0}x{1}-{2}" -f $Width,$Height,[guid]::NewGuid().ToString('N').Substring(0,8))
[void][IO.Directory]::CreateDirectory($dir)
$exe=Join-Path (Resolve-Path $Engine) 'Binaries\Win64\UnrealEditor-Cmd.exe'
[Environment]::SetEnvironmentVariable('UE-LocalDataCachePath',"$root\Saved\Cache",'Process')
$log=Join-Path $dir 'Touch.log'
$flags=@(('"'+$root+'\Frontier.uproject"'),'/Game/Maps/RedArsenal','-game','-Multiprocess','-NoTurnkey',
    '-NoAutoSDK','-NoZen','-NoRemoteShaderCompile','-NoUBA','-NoXGE','-NoSharedDDC','-NoDependsGathering','-corelimit=4',
    '-ini:Engine:[DevOptions.Shaders]:bAllowAsynchronousShaderCompiling=False','-DDC=(EnginePak=InstalledEnginePak,Local)',
    '-FrontierMenuTest','-DeckFlow','-FrontierMobileQA','-FrontierTouchAudit',
    '-UseFixedTimeStep','-fps=30','-seconds=75','-dx11','-windowed','-RenderOffscreen',"-ResX=$Width","-ResY=$Height",
    '-unattended','-nosplash','-NoLoadingScreen','-NoVSync','-NoP4','-NoCrashDialog','-NoCrashReportClient',
    '-AudioMixer','-MuteAudio','-NoOnlineSubsystem','-NoNetwork','-NoEOS','-NoAnalytics','-NoEpicPortal',
    '-NoSendAnalytics','-NoScreenMessages','-NoLogTimes','-forcelogflush',
    '-DisablePlugins=RuntimeTelemetry,StudioTelemetry,EditorTelemetry,HttpInsights,OnlineSubsystemEOS,EOSShared,EOSVoiceChat,ModelContextProtocol,AIAssistant,LauncherChunkInstaller,Sentry',
    '-ini:Engine:[HTTP]:bEnableHttp=False,[HTTP]:bUseNullHttp=True,[/Script/Engine.Engine]:MediumFontName=/Engine/EngineFonts/Roboto.Roboto,[/Script/Engine.Engine]:SmallFontName=/Engine/EngineFonts/Roboto.Roboto',
    ('-UserDir="'+$dir+'"'),('-abslog="'+$log+'"'))
if($Inset){$flags+='-FrontierTouchInset'}
if($Slate){$flags+='-FrontierTouchSlate'}
if($Career){$flags+='-FrontierTouchCareer'}
if($Scenario -ne 'Deck'){
    if($Career){throw 'Use Career only with Deck'}
    $flags+="-FrontierTouch$Scenario"
}
"LOG=$log"
$OldTemp=$env:Temp; $OldTmp=$env:TMP
try {
    $env:Temp=$env:TMP=$dir
    $run=Start-Process -FilePath $exe -WorkingDirectory (Split-Path -Parent $exe) -ArgumentList $flags -WindowStyle Hidden -PassThru
} finally { $env:Temp=$OldTemp; $env:TMP=$OldTmp }
if(!$run.WaitForExit(300000)){ $run.Kill(); throw "Timed out: $log" }
$body=[IO.File]::ReadAllText($log)
Select-String -Path $log -Pattern 'FRONTIER_TOUCH' |ForEach-Object {$_.Line}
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
