# Windows Development. Render the deck offscreen, using an isolated save and an isolated account.
[CmdletBinding()]
param([string]$Package,[string]$Output,[ValidateRange(640,3840)][int]$Width=1600,
      [ValidateRange(360,2160)][int]$Height=900,[switch]$MobilePreview,[switch]$English)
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
if($English){$flags+='-FrontierAresEN'}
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
   !$body.Contains('FRONTIER_ARES PASS upgrades=119 sites=6 services=6 pick=6 modal=1 cameraBlocked=1')){throw "Ares checks failed. See $log"}
$screens=@(Get-ChildItem "$dir\Saved\Screenshots\Windows\*.png" -File|Sort-Object Name)
$names=@('AresLanding','AresWarehouseDialog','AresBuilding','AresWarehouse','AresMax','AresScan','AresLabDialog')
$labels=@('foundation','warehouse-dialog','assembly','warehouse-detail','colony','radar','laboratory-dialog')
$captures=[regex]::Matches($body,'FRONTIER_MENU_SHOT frame=\d+ ([\w-]+)')
if($screens.Count -ne $names.Count -or $captures.Count -ne $names.Count -or (Get-ChildItem $dir -Recurse -Filter *.sav)){ throw "Screenshots or profile isolation failed: $log" }
for($n=0;$n -lt $names.Count;++$n){
    if($captures[$n].Groups[1].Value -ne $labels[$n]){throw "Unexpected capture order: $log"}
    $bytes=[IO.File]::ReadAllBytes($screens[$n].FullName)
    if($bytes.Length -lt 24 -or [Text.Encoding]::ASCII.GetString($bytes,1,3) -ne 'PNG' -or
        ($bytes[18]*256+$bytes[19]) -ne $Width -or ($bytes[22]*256+$bytes[23]) -ne $Height){
        throw "Unexpected PNG or render dimensions for $($names[$n]): $log"
    }
    Copy-Item -LiteralPath $screens[$n].FullName -Destination "$dir\$($names[$n]).png"
}
"PASS Ares. 119 upgrades, 6 services, 6 pick tests, modal camera lock, 7 renders. $dir"
