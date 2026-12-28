# Windows Development. Render the deck offscreen, using an isolated save and an isolated account.
[CmdletBinding()]
param([string]$Package,[string]$Output,[ValidateRange(640,3840)][int]$Width=1600,
      [ValidateRange(360,2160)][int]$Height=900,[switch]$MobilePreview)
$ErrorActionPreference='Stop'
$root=Split-Path -Parent $PSScriptRoot
if (!$Package){ $Package=Join-Path $root 'Builds\Windows' }
if (!$Output){ $Output=Join-Path $root 'Saved\WindowsQA\Ares' }
$Output=$ExecutionContext.SessionState.Path.GetUnresolvedProviderPathFromPSPath($Output)
$dir=Join-Path $Output ([guid]::NewGuid().ToString('N').Substring(0,8))
[void][IO.Directory]::CreateDirectory($dir)
$exe=Join-Path $Package 'Frontier\Binaries\Win64\Frontier.exe'
$log=Join-Path $dir 'Deck.log'
$flags=@('/Game/Maps/RedArsenal','-FrontierMenuTest','-DeckFlow','-FrontierAresQA','-UseFixedTimeStep',
    '-fps=30','-seconds=15','-dx11','-windowed','-RenderOffscreen',"-ResX=$Width","-ResY=$Height",
    '-unattended','-nosplash','-NoLoadingScreen','-NoVSync','-NoP4','-NoCrashDialog','-NoCrashReportClient',
    '-NoSound','-NoOnlineSubsystem','-NoNetwork','-NoEOS','-NoAnalytics','-NoEpicPortal',
    '-NoSendAnalytics','-NoScreenMessages','-NoLogTimes','-forcelogflush',
    '-DisablePlugins=RuntimeTelemetry,StudioTelemetry,EditorTelemetry,HttpInsights,OnlineSubsystemEOS,EOSShared,EOSVoiceChat,ModelContextProtocol',
    '-ini:Engine:[HTTP]:bEnableHttp=False,[HTTP]:bUseNullHttp=True',
    ('-UserDir="'+$dir+'"'),('-abslog="'+$log+'"'))
if($MobilePreview){
    $flags+='-FrontierMobileQA'
    $i=[array]::IndexOf($flags,($flags -like '-ini:Engine:*')[0])
    $flags[$i]+=',[/Script/Engine.Engine]:MediumFontName=/Engine/EngineFonts/Roboto.Roboto,[/Script/Engine.Engine]:SmallFontName=/Engine/EngineFonts/Roboto.Roboto'
}
"LOG=$log"
$run=Start-Process -FilePath $exe -WorkingDirectory (Split-Path -Parent $exe) -ArgumentList $flags -WindowStyle Hidden -PassThru
if(!$run.WaitForExit(160000)){ $run.Kill(); throw "Timed out: $log" }
$body=[IO.File]::ReadAllText($log)
if($run.ExitCode -ne 0 -or $body -match '(?im)^Log\w+: (Error|Fatal):|FRONTIER_MENU_TEST FAIL|Ensure condition failed|TravelFailure|fallback=1|FRONTIER_MUSIC unavailable' -or
   !$body.Contains('FRONTIER_ARES PASS upgrades=119 sites=6 services=6')){throw "Ares checks failed. See $log"}
$screens=@(Get-ChildItem "$dir\Saved\Screenshots\Windows\*.png" -File|Sort-Object Name)
if($screens.Count -ne 4 -or (Get-ChildItem $dir -Recurse -Filter *.sav)){ throw "Screenshots or profile isolation failed: $log" }
$names=@('AresLanding','AresBuilding','AresMax','AresScan')
for($n=0;$n -lt 4;++$n){Copy-Item -LiteralPath $screens[$n].FullName -Destination "$dir\$($names[$n]).png"}
"PASS Ares. 119 upgrades, 6 services. $dir"