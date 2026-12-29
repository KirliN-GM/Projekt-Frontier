# Mobile UI path in the cooked Windows Development build. Touch packets only.
[CmdletBinding()]
param([string]$Package,[string]$Output,[ValidateRange(640,3840)][int]$Width=1800,
      [ValidateRange(360,2160)][int]$Height=810,[switch]$Inset,[switch]$Slate,[switch]$Career,
      [ValidateSet('Deck','Ship','Crew','Private')][string]$Scenario='Deck')
$ErrorActionPreference='Stop'
$root=Split-Path -Parent $PSScriptRoot
if (!$Package){ $Package=Join-Path $root 'Builds\Windows' }
if (!$Output){ $Output=Join-Path $root 'Saved\WindowsQA\B7Touch' }
$Output=$ExecutionContext.SessionState.Path.GetUnresolvedProviderPathFromPSPath($Output)
$dir=Join-Path $Output ("{0}x{1}-{2}" -f $Width,$Height,[guid]::NewGuid().ToString('N').Substring(0,8))
[void][IO.Directory]::CreateDirectory($dir)
$exe=Join-Path (Resolve-Path $Package) 'Frontier\Binaries\Win64\Frontier.exe'
$log=Join-Path $dir 'Touch.log'
$flags=@('/Game/Maps/RedArsenal','-FrontierMenuTest','-DeckFlow','-FrontierMobileQA','-FrontierTouchAudit',
    '-UseFixedTimeStep','-fps=30','-seconds=75','-dx11','-windowed','-RenderOffscreen',"-ResX=$Width","-ResY=$Height",
    '-unattended','-nosplash','-NoLoadingScreen','-NoVSync','-NoP4','-NoCrashDialog','-NoCrashReportClient',
    '-AudioMixer','-MuteAudio','-NoOnlineSubsystem','-NoNetwork','-NoEOS','-NoAnalytics','-NoEpicPortal',
    '-NoSendAnalytics','-NoScreenMessages','-NoLogTimes','-forcelogflush',
    '-DisablePlugins=RuntimeTelemetry,StudioTelemetry,EditorTelemetry,HttpInsights,OnlineSubsystemEOS,EOSShared,EOSVoiceChat,ModelContextProtocol',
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
$run=Start-Process -FilePath $exe -WorkingDirectory (Split-Path -Parent $exe) -ArgumentList $flags -WindowStyle Hidden -PassThru
if(!$run.WaitForExit(160000)){ $run.Kill(); throw "Timed out: $log" }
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
