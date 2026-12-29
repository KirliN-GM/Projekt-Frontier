#Requires -Version 7.0
# Mobile preview and fixed-step route audits in Unreal Editor. Uses isolated test profiles.
[CmdletBinding()]
param(
    [string]$Engine="$env:USERPROFILE\Epic Games\UE_5.9\Engine",
    [ValidateRange(17,21)][int[]]$Maps=(17..21),
    [ValidateRange(0,5)][int[]]$Pilots=@(4,5,0,2,1,3),
    [ValidateRange(1,4)][int]$Workers=2,
    [switch]$Render,
    [switch]$Thumbnails,
    [string]$Output
)
$ErrorActionPreference='Stop'
$root=Split-Path -Parent $PSScriptRoot
$exe=Join-Path $Engine 'Binaries\Win64\UnrealEditor-Cmd.exe'
if ($Thumbnails){ $Render=$true }
if (!$Output) { $Output=Join-Path $root ('Saved\WindowsQA\Signal-'+[guid]::NewGuid().ToString('N').Substring(0,8)) }
if(Test-Path -LiteralPath $Output){ throw "Use an empty output path: $Output" }
$Output=[IO.Directory]::CreateDirectory($Output).FullName
[Environment]::SetEnvironmentVariable('UE-LocalDataCachePath',"$root\Saved\Cache",'Process')
$cases=if($Render) {
    [pscustomobject]@{Map=17;Role=0}
} else {
    foreach($role in $Pilots){foreach($mid in $Maps){[pscustomobject]@{Map=$mid;Role=$role}}}
}
$results=$cases | ForEach-Object -ThrottleLimit $Workers -Parallel {
    $ErrorActionPreference='Stop'
    $mid=$_.Map
    $pilot=$_.Role
    $rendering=[bool]$using:Render
    $thumbnail=[bool]$using:Thumbnails
    $folder=[IO.Directory]::CreateDirectory((Join-Path $using:Output "M$mid-R$pilot")).FullName
    $log="$folder\run.log"
    $flags=@(('"'+$using:root+'\Frontier.uproject"'),"/Game/Maps/RedArsenal?Mission=${mid}?Pilot=${pilot}?Launch",
        '-game','-FrontierVerify','-FrontierMobileQA','-NoP4','-Multiprocess','-NoTurnkey',
        '-NoAutoSDK','-NoZen','-NoRemoteShaderCompile','-NoUBA','-NoXGE','-NoSharedDDC','-NoDependsGathering','-corelimit=4',
        '-ini:Engine:[DevOptions.Shaders]:bAllowAsynchronousShaderCompiling=False','-DDC=(EnginePak=InstalledEnginePak,Local)',
        '-unattended','-nosplash','-NoLoadingScreen','-NoVSync','-NoCrashDialog','-NoCrashReportClient','-NoSound',
        '-NoOnlineSubsystem','-NoNetwork','-NoEOS','-NoAnalytics','-NoEpicPortal','-NoSendAnalytics','-NoScreenMessages',
        '-NoLogTimes','-forcelogflush','-fps=30',
        '-DisablePlugins=RuntimeTelemetry,StudioTelemetry,EditorTelemetry,HttpInsights,OnlineSubsystemEOS,EOSShared,EOSVoiceChat,ModelContextProtocol,AIAssistant,LauncherChunkInstaller,Sentry',
        '-ini:Engine:[HTTP]:bEnableHttp=False,[HTTP]:bUseNullHttp=True,[/Script/Engine.Engine]:MediumFontName=/Engine/EngineFonts/Roboto.Roboto,[/Script/Engine.Engine]:SmallFontName=/Engine/EngineFonts/Roboto.Roboto',
        ('-UserDir="'+$folder+'"'),('-abslog="'+$log+'"'))
    if ($rendering) {
        $flags+=@('-dx11','-windowed','-RenderOffscreen','-UseFixedTimeStep','-FrontierSurveyView','-FrontierSurveyAll','-FrontierTraversalTest','-seconds=60')
        if($thumbnail){ $flags+=@('-ResX=1024','-ResY=512') }else{ $flags+=@('-ResX=1800','-ResY=900') }
    } else {
        $flags+=@('-NullRHI','-benchmark','-FrontierRoute','-FrontierTraversalTest','-FrontierFlightTest','-FrontierCombat','-seconds=1800','-FrontierKitTrial=1','-NoPython','-NoAsyncLoadingThread','-NoCompileShaders')
    }
    $proc=Start-Process -FilePath $using:exe -ArgumentList $flags -WorkingDirectory (Split-Path -Parent $using:exe) -WindowStyle Hidden -PassThru
    if(!$proc.WaitForExit(480000)){ $proc.Kill(); throw "Signal timeout at $folder" }
    $body=[IO.File]::ReadAllText($log)
    $ok=$proc.ExitCode -eq 0 -and $body -notmatch '(?im)^Log\w+: (Error|Fatal):|FRONTIER_\w+ FAIL|Ensure condition failed|TravelFailure'
    if ($rendering) {
        foreach($id in 17..21){
            if($body -notmatch "FRONTIER_COLONY map=$id " -or $body -notmatch "FRONTIER_TRAVERSAL_AUDIT PASS map=$id " -or
                $body -notmatch "FRONTIER_HABITAT map=$id sectors=11 triangles=[1-9][0-9]+ detail=0 alloy=1"){$ok=$false}
            foreach($shot in 0..4){
                $image=Get-ChildItem -LiteralPath $folder -Recurse -Filter "V$id-$shot.png"
                if(!$image -or $image.Length -lt 100000){$ok=$false; continue}
                if($shot -eq 0){$first=(Get-FileHash -LiteralPath $image.FullName).Hash}
                if($shot -eq 4 -and (Get-FileHash -LiteralPath $image.FullName).Hash -eq $first){$ok=$false}
            }
        }
    } else {
        foreach ($needle in @("FRONTIER_TRAVERSAL_AUDIT PASS map=$mid ","FRONTIER_TRIAL_BUILD map=$mid role=$pilot ",
            "FRONTIER_ROUTE PASS map=$mid role=$pilot ","sectors=12 jobs=14 deck=4","FRONTIER_FLIGHT END map=$mid pickup=1 skipped=0",
            "FRONTIER_B7_ROUTE map=$mid role=$pilot ")){
            if(!$body.Contains($needle)){$ok=$false}
        }
    }
    [pscustomobject]@{Map=$mid;Role=$pilot;Passed=$ok;Log=$log;Summary=[regex]::Match($body,'FRONTIER_B7_ROUTE [^\r\n]+').Value}
}
$results | Sort-Object Map,Role | Export-Csv -LiteralPath "$Output\results.csv"
$results | Select-Object Map,Role,Passed
if($Render) {
    Add-Type -AssemblyName System.Drawing
    function Measure-FrameChange([string]$a,[string]$b) {
        $old=[Drawing.Bitmap]::new($a)
        $new=[Drawing.Bitmap]::new($b)
        try{
            if ($old.Width -ne $new.Width -or $old.Height -ne $new.Height){throw 'Survey frame size mismatch'}
            $changed=0;$all=0;$peak=0
            for($x=2;$x -lt $old.Width;$x+=8){
              for($y=3;$y -lt $old.Height;$y+=8){
                 $l=$old.GetPixel($x,$y); $r=$new.GetPixel($x,$y)
                 $d=[Math]::Abs($l.R-$r.R)+[Math]::Abs($l.G-$r.G)+[Math]::Abs($l.B-$r.B)
                 if($d -gt 48){$changed++}
                 if($d -gt $peak){$peak=$d}
                 $all++
              }
            }
            "$changed/$all with RGB delta > 48, maximum $peak"
            if ($changed -lt 3 -or $peak -lt 90){throw "No visible variation: $a"}
        } finally { $old.Dispose(); $new.Dispose() }
    }

    $captures=Split-Path -Parent (@($results)[0].Log)
    foreach($id in 17..21){
        $a=Get-ChildItem -LiteralPath $captures -Recurse -Filter "V$id-0.png"
        $b=Get-ChildItem -LiteralPath $captures -Recurse -Filter "V$id-4.png"
        "M$id "+(Measure-FrameChange $a.FullName $b.FullName)
    }
}
if(@($results | Where-Object {!$_.Passed}).Count -or @($results).Count -ne @($cases).Count){ throw "Signal failures at $Output" }
"PASS Signal $(@($results).Count) cases at $Output"
