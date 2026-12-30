# Use the editor's game mode and an in-memory career. A package is optional.
[CmdletBinding()]
param([string]$Package,[string]$Output,[ValidateRange(640,3840)][int]$Width=1600,
      [ValidateRange(360,2160)][int]$Height=900,[switch]$MobilePreview,[switch]$English,
      [string]$Engine="$env:USERPROFILE\Epic Games\UE_5.9\Engine")
$ErrorActionPreference='Stop'
$root=Split-Path -Parent $PSScriptRoot
if (!$Output){ $Output=Join-Path $root 'Saved\WindowsQA\Ares' }
$Output=$ExecutionContext.SessionState.Path.GetUnresolvedProviderPathFromPSPath($Output)
$dir=Join-Path $Output ([guid]::NewGuid().ToString('N').Substring(0,8))
[void][IO.Directory]::CreateDirectory($dir)
$exe=if($Package){Join-Path $Package 'Frontier\Binaries\Win64\Frontier.exe'}else{Join-Path $Engine 'Binaries\Win64\UnrealEditor-Cmd.exe'}
$log=Join-Path $dir 'Deck.log'
$flags=@('/Game/Maps/RedArsenal','-FrontierMenuTest','-DeckFlow','-FrontierAresQA','-UseFixedTimeStep',
    '-fps=30','-seconds=15','-dx11','-windowed','-RenderOffscreen',"-ResX=$Width","-ResY=$Height",
    '-unattended','-nosplash','-NoLoadingScreen','-NoVSync','-NoP4','-NoCrashDialog','-NoCrashReportClient',
    '-NoSound','-NoOnlineSubsystem','-NoNetwork','-NoEOS','-NoAnalytics','-NoEpicPortal',
    '-NoSendAnalytics','-NoScreenMessages','-NoLogTimes','-forcelogflush',
    '-DisablePlugins=RuntimeTelemetry,StudioTelemetry,EditorTelemetry,HttpInsights,OnlineSubsystemEOS,EOSShared,EOSVoiceChat,ModelContextProtocol,AIAssistant,LauncherChunkInstaller,Sentry',
    '-ini:Engine:[HTTP]:bEnableHttp=False,[HTTP]:bUseNullHttp=True,[Zen]:AutoLaunch=False,[CrashReportClient]:bSendLogFile=False,[CrashReportClient]:bAgreeToCrashUpload=False,[CrashReportClient]:bSendUnattendedBugReports=False,[DevOptions.Shaders]:bAllowAsynchronousShaderCompiling=False',
    ('-UserDir="'+$dir+'"'),('-abslog="'+$log+'"'))
if(!$Package){
    $flags=@(('"'+$root+'\Frontier.uproject"'),$flags[0],'-game','-Multiprocess','-NoTurnkey',
        '-NoAutoSDK','-NoLiveCoding','-NoPython','-NoEditorDomain','-NoRemoteShaderCompile','-NoXGE',
        '-NoUBA','-NoSourceControl','-NoZen','-NoDependsGathering','-NoSharedDDC','-NoMessaging',
        '-DDC=(EnginePak=InstalledEnginePak,Local)','-noraytracing','-corelimit=4',
        '-ini:EditorPerProjectUserSettings:[/Script/ModelContextProtocol.ModelContextProtocolSettings]:bAutoStartServer=False'
    )+$flags[1..($flags.Count-1)]
}
if($English){$flags+='-FrontierAresEN'}
if($MobilePreview){
    $flags+='-FrontierMobileQA'
    $i=[array]::IndexOf($flags,($flags -like '-ini:Engine:*')[0])
    $flags[$i]+=',[/Script/Engine.Engine]:MediumFontName=/Engine/EngineFonts/Roboto.Roboto,[/Script/Engine.Engine]:SmallFontName=/Engine/EngineFonts/Roboto.Roboto'
}
"LOG=$log"
$started=Get-Date
$oldCache=[Environment]::GetEnvironmentVariable('UE-LocalDataCachePath','Process')
try {
    [Environment]::SetEnvironmentVariable('UE-LocalDataCachePath',"$root\Saved\Cache",'Process')
    $run=Start-Process -FilePath $exe -WorkingDirectory (Split-Path -Parent $exe) -ArgumentList $flags -WindowStyle Hidden -PassThru
} finally {
    [Environment]::SetEnvironmentVariable('UE-LocalDataCachePath',$oldCache,'Process')
}
if(!$run.WaitForExit(300000)){ $run.Kill(); throw "Timed out: $log" }
$body=[IO.File]::ReadAllText($log)
if($run.ExitCode -ne 0 -or $body -match '(?im)^Log\w+: (Error|Fatal):|FRONTIER_MENU_TEST FAIL|Ensure condition failed|TravelFailure|fallback=1|FRONTIER_MUSIC unavailable' -or
   !$body.Contains('FRONTIER_ARES PASS upgrades=120 sites=6 services=6 pick=6 modal=1 cameraBlocked=1 clock=1')){throw "Ares checks failed. See $log"}
$life=@([regex]::Matches($body,'FRONTIER_ARES_LIFE hq=(\d+) population=(\d+) vehicles=(\d+) drones=(\d+) work=(-?\d+) ruins=(\d+) atlas=(\d+)') | ForEach-Object {
    [pscustomobject]@{HQ=[int]$_.Groups[1].Value;People=[int]$_.Groups[2].Value;Vehicles=[int]$_.Groups[3].Value
        Drones=[int]$_.Groups[4].Value;Site=[int]$_.Groups[5].Value;Ruins=[int]$_.Groups[6].Value;Atlas=[int]$_.Groups[7].Value}
})
$life | Format-Table -AutoSize
if(!$life.Count -or ($life | Where-Object Atlas -ne 1)){ throw "Missing reconstruction material: $log" }
$phase=0
foreach($expected in @('0/-1/6','0/0/6','1/-1/5','1/1/5','1/-1/4','1/0/4','2/-1/4','20/-1/0')){
    while($phase -lt $life.Count -and "$($life[$phase].HQ)/$($life[$phase].Site)/$($life[$phase].Ruins)" -ne $expected){ ++$phase }
    if($phase -eq $life.Count){ throw "Missing HQ/work site/ruins phase $expected in $log" }
    ++$phase
}
foreach($metric in @('People','Vehicles','Drones')){
    if($life[-1].$metric -le $life[0].$metric){ throw "No growth in $metric in $log" }
}
$screens=@(Get-ChildItem -LiteralPath $dir -Recurse -Filter 'ScreenShot*.png' -File | Sort-Object Name)
if(!$Package -and !$screens.Count) {
    $screens=@(Get-ChildItem -LiteralPath "$root\Saved\Screenshots\WindowsEditor" -Filter 'ScreenShot*.png' -File |
        Where-Object { $_.LastWriteTime -ge $started } | Sort-Object Name)
}
$names=@('AresLanding','AresCommandDialog','AresCommandWorks','AresCommandRepaired','AresWarehouseDialog',
    'AresBuilding','AresCommandRestored','AresWarehouse','AresMax','AresScan','AresLabDialog')
$labels=@('foundation','command-dialog','command-works','command-repaired','warehouse-dialog',
    'assembly','command-restored','warehouse-detail','colony','radar','laboratory-dialog')
if($MobilePreview -and [regex]::Matches($body,'FRONTIER_MOBILE_VIEW ').Count -ne $names.Count){ throw "Mobile HUD validation failed: $log" }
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
"PASS Ares. 120 timed builds, 6 services, 6 pick tests, modal camera lock, 11 renders. $dir"
