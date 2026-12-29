# Run on a cooked Win64 Development game. Always isolate saves.
[CmdletBinding()]
param([string]$Package,[string]$Output,[ValidateRange(1,21)][ValidateScript({$_ -ne 16})][int]$Map=4,
      [ValidateRange(0,5)][int[]]$Roles=(0..5),[switch]$Transport,[switch]$Audit)
$ErrorActionPreference='Stop'
$root=Split-Path -Parent $PSScriptRoot
if(!$Package){$Package=Join-Path $root 'Builds\Windows'}
if(!$Output){$Output=Join-Path $root 'Saved\WindowsQA\Rescue'}
$exe=Join-Path $Package 'Frontier\Binaries\Win64\Frontier.exe'
$level=if($Map -eq 1){'MapOne'}else{'RedArsenal'}
foreach($pilot in $Roles){
    $view=$pilot%3
    $case=if($Audit){"Props-$Map-$pilot"}elseif($Transport){"Flight-$Map-$pilot"}else{"Down-$Map-$pilot"}
    $out=Join-Path $Output $case
    [void][IO.Directory]::CreateDirectory($out)
    $log=Join-Path $out 'Test.log'
    $flags=@("/Game/Maps/$($level)?Pilot=$($pilot)?Mission=$($Map)?Launch",'-FrontierVerify',
        '-unattended','-nosplash','-NoSound','-benchmark','-fps=30','-windowed','-RenderOffscreen',
        '-NoP4','-NoCrashDialog','-NoLoadingScreen','-NoCrashReportClient','-NoOnlineSubsystem','-NoEOS','-NoNetwork',
        '-NoAnalytics','-NoEpicPortal','-NoSendAnalytics','-NoScreenMessages','-NoLogTimes','-forcelogflush',
        '-DisablePlugins=RuntimeTelemetry,StudioTelemetry,EditorTelemetry,HttpInsights,OnlineSubsystemEOS,EOSShared,EOSVoiceChat,ModelContextProtocol',
        '-ini:Engine:[HTTP]:bEnableHttp=False,[HTTP]:bUseNullHttp=True',
        '-dx11','-ResX=1280','-ResY=720','-NoVSync',('-UserDir="'+$out+'"'),('-abslog="'+$log+'"'))
    if($Audit){
        $flags+=@('-FrontierRescueTest','-FrontierTraversalTest','-seconds=2','-ExecCmds="showflag.Rendering 0"')
        $checks=@("FRONTIER_RESCUE PASS map=$Map role=$pilot","FRONTIER_TRAVERSAL_AUDIT PASS map=$Map ")
        $shots=@()
    }elseif($Transport){
        $flags+=@('-FrontierTraverse','-FrontierVisual','-seconds=32')
        $checks=@("FRONTIER_FLIGHT END map=$Map pickup=0 skipped=0","FRONTIER_FLIGHT END map=$Map pickup=1 skipped=0",
            "FRONTIER_KESTREL map=$Map pickup=0 added_triangles=5392","FRONTIER_KESTREL map=$Map pickup=1 added_triangles=5392")
        $shots=0..3|ForEach-Object {"Map$Map-Drop$_.png"; "Map$Map-Pickup$_.png"}
        $shots+=@("Map$Map-DropWash.png","Map$Map-PickupWash.png")
    }else{
        $flags+=@('-FrontierDeathAudit',"-FrontierDeathView=$view",'-seconds=7')
        $checks=@("FRONTIER_DEATH PASS map=$Map role=$pilot captures=4")
        $shots=0..3|ForEach-Object {"Map$Map-Death-$pilot-$view-$_.png"}
    }
    $begin=Get-Date
    $run=Start-Process -FilePath $exe -WorkingDirectory (Split-Path -Parent $exe) -ArgumentList $flags -WindowStyle Hidden -PassThru
    if(!$run.WaitForExit(200000)){ $run.Kill(); throw "Timeout $case" }
    $report=[IO.File]::ReadAllText($log)
    if($run.ExitCode -ne 0 -or (Get-Item $log).LastWriteTime -lt $begin -or
       $report -match '(?m)^Log\w+: Error: |Fatal error:|Ensure condition failed|TravelFailure'){throw "Check $log"}
    foreach($check in $checks){if(!$report.Contains($check)){throw "Missing $check in $log"}}
    if ($Transport -and !$Audit){
        if ([regex]::Matches($report,'FRONTIER_EXHAUST nozzles=4 triangles=2744 fields=6 threads=5 batches=1').Count -ne 2){
            throw "Expected a working exhaust system on both flights in $log"
        }
        $jets=[regex]::Matches($report,"FRONTIER_DOWNWASH map=$Map peak=(\d+) limit=148 cleared_walk=1 departure=(\d+)")
        if ($jets.Count -ne 2 -or [int]$jets[0].Groups[2].Value -ne 0 -or
            [int]$jets[1].Groups[2].Value -notin (1..148)){
            throw "Missing or stale takeoff dust in $log"
        }
        foreach($sample in $jets){
            if ([int]$sample.Groups[1].Value -notin (24..148)){throw "Invalid landing dust in $log"}
        }
    }
    foreach($name in $shots){
        $png=Get-Item -LiteralPath (Join-Path $out "Saved\Screenshots\Windows\$name")
        if($png.LastWriteTime -lt $begin -or $png.Length -lt 4096){throw "Missing or stale $name"}
    }
    Write-Output "PASS $case $($shots.Count) frames"
}
