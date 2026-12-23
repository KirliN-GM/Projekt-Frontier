# Run the cooked Development game using its own PAK and shaders, without an editor.
[CmdletBinding()]
param([string]$Package,[string]$Output,[switch]$DX11,[switch]$Route,[int[]]$Maps=(1..16))
$ErrorActionPreference='Stop'
$root=Split-Path -Parent $PSScriptRoot
if (!$Package){$Package=Join-Path $root 'Builds\Windows'}
if (!$Output){$Output=Join-Path $root 'Saved\WindowsQA'}
$exe=Join-Path $Package 'Frontier\Binaries\Win64\Frontier.exe'
foreach($item in $exe,(Join-Path $Package 'Frontier.exe')){
    if(!(Test-Path -LiteralPath $item -PathType Leaf)){throw "Missing $item"}
}
$packs=Get-ChildItem (Join-Path $Package 'Frontier\Content\Paks') -Filter '*.pak' -File
if(!$packs.Count){throw 'Missing Windows content'}
[void][IO.Directory]::CreateDirectory($Output)
$log=Join-Path $Output $(if ($DX11){'GameUI11.log'}else{'GameUI.log'})
$common=@('-unattended','-nosplash','-NoSound','-benchmark','-fps=30','-windowed','-RenderOffscreen',
    '-NoP4','-NoCrashDialog','-NoLoadingScreen','-NoCrashReportClient','-NoOnlineSubsystem','-NoEOS','-NoNetwork',
    '-NoAnalytics','-NoEpicPortal','-NoSendAnalytics','-NoScreenMessages','-NoLogTimes','-forcelogflush',
    '-DisablePlugins=RuntimeTelemetry,StudioTelemetry,EditorTelemetry,HttpInsights,OnlineSubsystemEOS,EOSShared,EOSVoiceChat,ModelContextProtocol',
    '-ini:Engine:[HTTP]:bEnableHttp=False,[HTTP]:bUseNullHttp=True',
    ('-UserDir="'+$Output+'"'))
if ($Route) {
    # Cooked meshes need a graphics device, even when running without a window.
    # Skip drawing the world, not the RHI or the mission/character simulation.
    foreach ($id in $Maps) {
        if ($id -lt 1 -or $id -gt 16){throw "Invalid map $id"}
        $level=if ($id -eq 1){'MapOne'}else{'RedArsenal'}
        $pilot=($id-1)%5
        $log=Join-Path $Output "Route-$id.log"
        $flags=@("/Game/Maps/$($level)?Pilot=$($pilot)?Mission=$($id)?Launch",
            '-FrontierVerify','-FrontierRoute','-FrontierFlightTest','-FrontierCombat','-seconds=1800',
            '-dx11','-ResX=640','-ResY=360','-NoVSync','-ExecCmds="showflag.Rendering 0"',('-abslog="'+$log+'"'))+$common
        $begin=Get-Date
        $run=Start-Process -FilePath $exe -WorkingDirectory (Split-Path -Parent $exe) -ArgumentList $flags -WindowStyle Hidden -PassThru
        if (!$run.WaitForExit(240000)){ $run.Kill(); throw "Route timeout $id" }
        if ($run.ExitCode -ne 0 -or !(Test-Path -LiteralPath $log) -or (Get-Item $log).LastWriteTime -lt $begin){
            throw "Check route $id, exit code $($run.ExitCode)"
        }
        $report=[IO.File]::ReadAllText($log)
        $pass=[regex]::Match($report,"FRONTIER_ROUTE PASS map=$id role=$pilot frame=(\d+) deaths=(\d+) sectors=(\d+) jobs=(\d+) deck=(\d+) distance_m=([0-9.]+) max_step_cm=([0-9.]+) plans=(\d+)")
        $retries=[regex]::Matches($report,"FRONTIER_ROUTE respawn map=$id count=").Count
        if (!$pass.Success -or $retries -ne [int]$pass.Groups[2].Value -or
            ($id -eq 16 -and $pass.Groups[5].Value -ne '2') -or
            $report -match '(?m)^Log\w+: Error: |Fatal error:|Ensure condition failed|TravelFailure|FRONTIER_CREATURE missing|FRONTIER_TRAVERSE'){
            throw "Failed route $id. Check $log"
        }
        foreach ($needle in @("FRONTIER_FLIGHT END map=$id pickup=0 skipped=0","FRONTIER_ROUTE arena map=$id ",
            "FRONTIER_FLIGHT END map=$id pickup=1 skipped=0",'FRONTIER_CREATURE rigs=42 frames=51')) {
            if ([regex]::Matches($report,$needle).Count -ne 1) {throw "Expected once: $needle"}
        }
        Write-Output $pass.Value
    }
    return
}
$flags=@('/Game/Maps/RedArsenal','-FrontierMenuTest','-DeckFlow','-seconds=12','-ResX=1280','-ResY=720',('-abslog="'+$log+'"'))+$common
if($DX11){$flags+='-dx11'}
$begin=Get-Date
$run=Start-Process -FilePath $exe -WorkingDirectory (Split-Path -Parent $exe) -ArgumentList $flags -WindowStyle Hidden -PassThru
if(!$run.WaitForExit(240000)){ $run.Kill(); throw "Windows game timed out. Check $log" }
if($run.ExitCode -ne 0 -or !(Test-Path -LiteralPath $log) -or (Get-Item $log).LastWriteTime -lt $begin){
    throw "Windows game failed or did not log. Exit $($run.ExitCode). Check $log"
}
$txt=[IO.File]::ReadAllText($log)
if($txt -match '(?m)^Log\w+: Error: |Fatal error:|Ensure condition failed|TravelFailure|FRONTIER_MENU_TEST FAIL|Failed to compile Material|Failed to find shader') {
    throw "Windows content error. Check $log"
}
foreach($token in 'FRONTIER_PORTRAIT proxy=0','FRONTIER_MENU_TEST PASS','FRONTIER_CREATURE rigs=42','FRONTIER_MENU_SHOT frame=61 medic','FRONTIER_MENU_SHOT frame=67 classes'){
    if(!$txt.Contains($token)){throw "Missing $token in $log"}
}
$count=[regex]::Matches($txt,'FRONTIER_MENU_SHOT frame=').Count
if($count -ne 25){throw "Only $count views in $log"}
# Successful button presses alone do not catch an empty scene capture. Sample the
# fixed 720p test poses from helmet to boots. Limits separate the current five
# armours from their unoccupied hangars and the isolated floating weapon case.
$frames=@([regex]::Matches($txt,'FRONTIER_MENU_SHOT frame=\d+ (\w+)') | ForEach-Object {$_.Groups[1].Value})
$shots=@(Get-ChildItem (Join-Path $Output 'Saved\Screenshots\Windows') -Filter 'ScreenShot*.png' -File |
    Where-Object {$_.LastWriteTime -ge $begin -and $_.Length -gt 0} | Sort-Object Name)
if ($shots.Count -ne $count -or $frames.Count -ne $count){throw "Missing screenshots from this run. Check $log"}
Add-Type -AssemblyName System.Drawing
foreach ($key in 'home','recon','assault','medic','classes'){
    $i=[array]::IndexOf($frames,$key)
    if ($i -lt 0){throw "Missing portrait view $key"}
    $bmp=[System.Drawing.Bitmap]::new($shots[$i].FullName)
    try {
        if ($bmp.Width -ne 1280 -or $bmp.Height -ne 720){throw 'Expected 1280 x 720 for the roster probe'}
        $dark=0; $warm=0; $legs=0
        for($y=165;$y -lt 525;$y+=4){
            for($x=525;$x -lt 617;$x+=4){
                $c=$bmp.GetPixel($x,$y)
                if ($c.R+$c.G+$c.B -lt 220){$dark++; if($y -gt 350){$legs++}}
                if ($c.R -gt $c.B+8){$warm++}
            }
        }
        $minLegs=if($key -eq 'home'){300}else{540}
        if ($dark -lt 540 -or $legs -lt $minLegs -or $warm -lt 400){
            throw "Check roster image $($shots[$i].FullName) ($key, dark=$dark, warm=$warm, legs=$legs)"
        }
    } finally { $bmp.Dispose() }
}
Write-Output "PASS cooked Windows game, $count UI views, 5 portraits, 42 rigs, code $($run.ExitCode)"
