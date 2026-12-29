# Windows Development or UnrealEditor -game. Keep audio mixing enabled but mute
# the output. FrontierMenuTest selects memory-only career and preference slots.
[CmdletBinding(DefaultParameterSetName='Package')]
param(
    [Parameter(ParameterSetName='Package')][string]$Package,
    [Parameter(ParameterSetName='Editor',Mandatory)][string]$Editor,
    [string]$Output,
    [switch]$Automation
)
$ErrorActionPreference='Stop'
$root=Split-Path -Parent $PSScriptRoot
$prefix=@()
if($Editor){
    $exe=(Resolve-Path -LiteralPath $Editor).Path
    $prefix=@(('"'+(Join-Path $root 'Frontier.uproject')+'"'),'-game')
}else{
    if(!$Package){$Package=Join-Path $root 'Builds\Windows'}
    $exe=(Resolve-Path -LiteralPath (Join-Path $Package 'Frontier\Binaries\Win64\Frontier.exe')).Path
}
if(!$Output){$Output=Join-Path $root 'Saved\WindowsQA\Dialogue'}
$dir=Join-Path ($ExecutionContext.SessionState.Path.GetUnresolvedProviderPathFromPSPath($Output)) ([guid]::NewGuid().ToString('N'))
[void][IO.Directory]::CreateDirectory($dir)
$log=Join-Path $dir 'Dialogue.log'
$flags=$prefix+@('/Game/Maps/RedArsenal','-FrontierMenuTest','-DeckFlow','-FrontierMobileQA',
    '-unattended','-nosplash','-NoLoadingScreen','-NoVSync','-NoP4','-NoCrashDialog','-NoCrashReportClient',
    '-NoOnlineSubsystem','-NoNetwork','-NoEOS','-NoAnalytics','-NoEpicPortal','-NoSendAnalytics',
    '-NoScreenMessages','-NoLogTimes','-forcelogflush',
    '-DisablePlugins=RuntimeTelemetry,StudioTelemetry,EditorTelemetry,HttpInsights,OnlineSubsystemEOS,EOSShared,EOSVoiceChat,ModelContextProtocol',
    '-ini:Engine:[HTTP]:bEnableHttp=False,[HTTP]:bUseNullHttp=True,[/Script/Engine.Engine]:MediumFontName=/Engine/EngineFonts/Roboto.Roboto,[/Script/Engine.Engine]:SmallFontName=/Engine/EngineFonts/Roboto.Roboto',
    ('-UserDir="'+$dir+'"'),('-abslog="'+$log+'"'))
if($Automation){
    # Don't drive the menu flow while running independent data tests.
    $flags=@($flags | Where-Object {$_ -ne '-DeckFlow'})
    $flags+=@('-NullRHI','-NoSound',
        '-ExecCmds="Automation RunTests Frontier.Audio.DialogueBurst+Frontier.Audio.English+Frontier.Audio.Pilot+Frontier.Data.Radio+Frontier.Data.MenuSave+Frontier.Data.CoopPolicy;Quit"',
        '-TestExit="Automation Test Queue Empty"')
}else{
    $flags+=@('-FrontierDialogueProbe','-FrontierVoiceTest','-AudioMixer','-MuteAudio',
        '-UseFixedTimeStep','-fps=30','-seconds=6','-dx11','-windowed','-RenderOffscreen','-ResX=1280','-ResY=720')
}
"LOG=$log"
$run=Start-Process -FilePath $exe -WorkingDirectory (Split-Path -Parent $exe) -ArgumentList $flags -WindowStyle Hidden -PassThru
if(!$run.WaitForExit(180000)){ $run.Kill(); throw "Timed out: $log" }
$body=[IO.File]::ReadAllText($log)
if($run.ExitCode -ne 0 -or $body -match '(?im)^Log\w+: (Error|Fatal):|FRONTIER_MENU_TEST FAIL|Ensure condition failed|TravelFailure'){
    throw "Dialogue check failed with exit code $($run.ExitCode). Check $log"
}
if(Get-ChildItem -LiteralPath $dir -Filter '*.sav' -Recurse -File){throw "Unexpected file save under $dir"}
if($Automation){
    foreach($name in 'DialogueBurst','English','Pilot','Radio','MenuSave','CoopPolicy'){
        if(!$body.Contains("Result={Success} Name={$name}")){throw "Missing automation success for $name in $log"}
    }
    'PASS DialogueBurst, English, Pilot, Radio, MenuSave and CoopPolicy'
}else{
    $samples=[regex]::Matches($body,'FRONTIER_DIALOGUE sample=(\d+) role=(\d+) en=(\d+) voice=(\d+)')
    if($samples.Count -ne 84 -or !$body.Contains('FRONTIER_DIALOGUE PASS samples=84 burst=30 idle=1200 stale=0') -or
        !$body.Contains('FRONTIER_SPEECH_RETURN PASS cycles=8 burst=24 idle=120 fresh=1') -or
        !$body.Contains('voice selector') -or $body.Contains('FRONTIER_PILOT_AUDIO FAIL')){
        throw "Missing mixer coverage in $log"
    }
    for($i=0;$i -lt 84;++$i){
        $expected='FRONTIER_DIALOGUE sample={0} role={1} en={2} voice={3}' -f $i,[Math]::Floor($i/14),([Math]::Floor($i/7)%2),($i%7)
        if($samples[$i].Value -ne $expected){throw "Unexpected mixer sample $i in $log"}
    }
    'PASS 8 suspend cycles and fresh speech, 84 mixer scenarios, 588 preview plays, no stale responses, 84 positive controls'
}
