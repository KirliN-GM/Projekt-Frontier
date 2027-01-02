# Run the cooked Development game using its own PAK and shaders, without an editor.
[CmdletBinding()]
param([string]$Package,[string]$Output,[switch]$DX11,[switch]$Route,[switch]$Armory,[switch]$FieldArms,[int[]]$Maps=(1..15)+(17..21),[switch]$MobilePreview,[switch]$PilotControls,[switch]$PilotAudio,[ValidateRange(-1,5)][int]$ForcePilot=-1,
    [switch]$Roster,[switch]$SuitQA,[switch]$Tour,[ValidateRange(-1,1)][int]$KitTrial=-1,[switch]$PressureQA,
    [ValidateRange(0,18)][float]$PoseTime,[switch]$WeaponFX,[switch]$ActionPoses)
if ($ActionPoses -and $WeaponFX){throw 'Use separate runs for action keyframes and live weapon effects.'}
if ($ActionPoses){$FieldArms=$true}
if ($WeaponFX){$FieldArms=$true}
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
if ($MobilePreview){
    $ini=[array]::IndexOf($common,($common -like '-ini:Engine:*')[0])
    $common[$ini]+=',[/Script/Engine.Engine]:MediumFontName=/Engine/EngineFonts/Roboto.Roboto,[/Script/Engine.Engine]:SmallFontName=/Engine/EngineFonts/Roboto.Roboto'
    $common+='-FrontierMobileQA'
}
if ((@($Route,$Armory,$FieldArms,$PilotControls,$PilotAudio,$Roster,$Tour) | Where-Object {$_}).Count -gt 1){ throw 'Select one test mode' }
if ($SuitQA) { $common+='-FrontierKitCheck' }
if ($Roster) {
    $flags=@('/Game/Maps/RedArsenal','-FrontierMenuTest','-DeckFlow','-FrontierShowSuits','-seconds=15',
        '-ResX=1920','-ResY=1080','-NoVSync',('-abslog="'+$log+'"'))+$common
    if ($DX11){$flags+='-dx11'}
    $begin=Get-Date
    $run=Start-Process -FilePath $exe -WorkingDirectory (Split-Path -Parent $exe) -ArgumentList $flags -WindowStyle Hidden -PassThru
    if (!$run.WaitForExit(150000)){ $run.Kill(); throw 'Suit camera timeout' }
    $report=[IO.File]::ReadAllText($log)
    if ($run.ExitCode -ne 0 -or (Get-Item $log).LastWriteTime -lt $begin -or
        $report -notmatch 'FRONTIER_SUIT_QA PASS' -or
        $report -match '(?m)^Log\w+: Error: |Fatal error:|Ensure condition failed|TravelFailure|FRONTIER_RIG missing|Failed to compile Material|Failed to find shader') {
        throw "Failed suit capture. Check $log"
    }
    $views=[regex]::Matches($report,'FRONTIER_MENU_SHOT frame=\d+ (\w+)')
    $shots=@(Get-ChildItem (Join-Path $Output 'Saved\Screenshots\Windows') -Filter 'ScreenShot*.png' |
        Where-Object {$_.LastWriteTime -ge $begin} | Sort-Object Name)
    if($shots.Count -ne 18 -or $views.Count -ne 18){throw "Missing views. Check $log"}
    foreach($name in 'Pathfinder','Vanguard','Lifeline','Relay','Bulwark','Breacher'){
        if(!$report.Contains("FRONTIER_ART $name portrait=1024x1536")){throw "Missing art for $name"}
    }
    foreach($idx in 0..5){
        if(!$report.Contains("FRONTIER_SCAN bound class=$idx bones=19 minLOD=0")){throw "Missing skeletal rig for operator $idx"}
        if($SuitQA -and !$report.Contains("FRONTIER_KIT class=$idx slots=6 modules=10")){throw "Missing fitted gear for operator $idx"}
    }
    for($i=0;$i -lt 18;++$i) {
        if($shots[$i].Length -lt 4096){throw 'Empty suit image'}
        Copy-Item -LiteralPath $shots[$i].FullName -Destination (Join-Path $Output ($views[$i].Groups[1].Value+'.png')) -Force
    }
    Write-Output 'PASS all six suits, full-body, detail and illustrated portraits'
    return
}
if ($PilotAudio){
    # Benchmark disables FApp::CanEverRenderAudio. Only mute the final output.
    $common=@($common | Where-Object {$_ -notin '-NoSound','-benchmark'})+@('-UseFixedTimeStep','-MuteAudio','-AudioMixer','-FrontierVoiceTest')
}
if ($PilotControls) {
    function Invoke-FrontierControlCheck([string]$Name,[string[]]$Options,[string[]]$Checks) {
        $path=Join-Path $Output "$Name.log"
        $flags=$Options+@('-ResX=1280','-ResY=720','-NoVSync',('-abslog="'+$path+'"'))+$common
        if ($DX11){$flags+='-dx11'}
        $begin=Get-Date
        $run=Start-Process -FilePath $exe -WorkingDirectory (Split-Path -Parent $exe) -ArgumentList $flags -WindowStyle Hidden -PassThru
        if (!$run.WaitForExit(150000)){ $run.Kill(); throw "Timeout $Name" }
        $report=[IO.File]::ReadAllText($path)
        if ($run.ExitCode -ne 0 -or (Get-Item $path).LastWriteTime -lt $begin -or
            $report -match '(?m)^Log\w+: Error: |Fatal error:|Ensure condition failed|TravelFailure|FRONTIER_(STICKS|AUTO_AIM) FAIL'){
            throw "Failed $Name. Check $path"
        }
        if ($report -match '(?im)Failed to compile Material.*M_PF_|Failed to load.*(M_PF_|T_PF_)') {
            throw "Missing or invalid Frontier surface. Check $path"
        }
        foreach ($check in $Checks){ if (!$report.Contains($check)){throw "Missing '$check' in $path"} }
        Write-Output "PASS $Name"
    }
    if (1 -in $Maps) {
        $tests='MVP','CommandStream','TwinSticks','StickBounds','ButtonSizes','MenuSave','ArmContact','SurfacePackages','Pilot','English','MobileBudget','CampaignAndArsenal','BatteryMode','Radio','RenderBudget','HudProfiles','CombatFX','AmmoVisuals','EnemyBudget','Debrief','Career','SquadRules','CoopPolicy','PersonalLoot','Stash','Builds','Settlement','Workshop','UnitySnapshot','PilotRig','Range','Ragdoll'
        Invoke-FrontierControlCheck 'PilotSuite' @('/Game/Maps/RedArsenal?Launch','-FrontierVerify',
            '-ExecCmds="Automation RunTests Frontier.Data.MVP+Frontier.Data.CommandStream+Frontier.Data.TwinSticks+Frontier.Data.StickBounds+Frontier.Data.ButtonSizes+Frontier.Data.MenuSave+Frontier.Data.ArmContact+Frontier.Art.SurfacePackages+Frontier.Audio+Frontier.Data.MobileBudget+Frontier.Data.CampaignAndArsenal+Frontier.Data.BatteryMode+Frontier.Data.Radio+Frontier.Data.RenderBudget+Frontier.Data.HudProfiles+Frontier.Data.CombatFX+Frontier.Data.AmmoVisuals+Frontier.Data.EnemyBudget+Frontier.Data.Debrief+Frontier.Data.Career+Frontier.Data.SquadRules+Frontier.Data.CoopPolicy+Frontier.Data.PersonalLoot+Frontier.Data.Stash+Frontier.Data.Builds+Frontier.Data.Settlement+Frontier.Data.Workshop+Frontier.Data.UnitySnapshot+Frontier.Data.PilotRig+Frontier.Data.Range+Frontier.Data.Ragdoll;Quit"',
            '-TestExit="Automation Test Queue Empty"') @($tests|ForEach-Object {"Result={Success} Name={$_}"})
        # A fixed timestep/benchmark suppresses UE's actual FPS limiter.
        $normalFlags=$common
        try {
            $common=@($common | Where-Object {$_ -notin '-benchmark','-fps=30'})
            $power=@('FRONTIER_POWER_QA PASS')
            if ($MobilePreview) { $power+='FRONTIER_RENDER_QA PASS' }
            Invoke-FrontierControlCheck 'Battery' @('/Game/Maps/RedArsenal','-FrontierMenuTest','-DeckFlow','-FrontierPowerQA',
                '-seconds=25') $power
        } finally { $common=$normalFlags }
        Invoke-FrontierControlCheck 'ClassBalance' @('/Game/Maps/RedArsenal?Mission=16?Launch','-FrontierVerify',
            '-FrontierAutoBalance','-seconds=2') @('FRONTIER_AUTO_BALANCE PASS trials=12')
    }
    foreach ($id in $Maps) {
        if ($id -lt 1 -or $id -gt 21){throw "Invalid map $id"}
        if ($id -in 1,15) {
            $level=if ($id -eq 1){'MapOne'}else{'RedArsenal'}
            Invoke-FrontierControlCheck "Sticks-$id" @("/Game/Maps/$($level)?Launch",'-FrontierStickTest','-FrontierMenuTest','-seconds=12') @("FRONTIER_STICKS PASS map=$id")
        }
        $level=if ($id -eq 1){'MapOne'}else{'RedArsenal'}
        $pilot=if($ForcePilot -ge 0){$ForcePilot}else{($id+3)%6}
        $aimChecks=@("FRONTIER_AUTO_AIM PASS map=$id role=$pilot")
        if ($id -ne 16) { $aimChecks+=@("FRONTIER_RESCUE PASS map=$id role=$pilot","FRONTIER_TRAVERSAL_AUDIT PASS map=$id ") }
        if ($id -eq 4) { $aimChecks+='FRONTIER_TRAVERSAL PASS map=4' }
        Invoke-FrontierControlCheck "Aim-$id" @("/Game/Maps/$($level)?Pilot=$($pilot)?Mission=$($id)?Launch",
            '-FrontierVerify','-FrontierAutoAimTest','-FrontierRescueTest','-FrontierTraversalTest','-seconds=2','-ExecCmds="showflag.Rendering 0"') $aimChecks
    }
    return
}
if ($FieldArms -or $Tour) {
    $expected='Horizon','Vektor','Mica','Spectra','Cyclone','Breach'
    $scenes=if($Tour){$Maps}else{1..6}
    foreach($id in $scenes) {
        if($id -lt 1 -or $id -gt 21 -or $id -eq 16){throw "Invalid scene $id"}
        $pilot=($id-1)%6
        if($ForcePilot -ge 0 -and $ForcePilot -ne $pilot){
            if(!$Tour){continue}
            $pilot=$ForcePilot
        }
        $level=if ($id -eq 1){'MapOne'}else{'RedArsenal'}
        $log=Join-Path $Output "ArmField-$pilot.log"
        if($Tour){$log=Join-Path $Output "Tour-$id.log"}
        $flags=@("/Game/Maps/$($level)?Pilot=$($pilot)?Mission=$($id)?Launch",
            '-FrontierVerify','-FrontierVisual','-seconds=12','-ResX=1280','-ResY=720','-NoVSync',('-abslog="'+$log+'"'))+$common
        if($DX11){$flags+='-dx11'}
        if($WeaponFX){$flags+='-FrontierFXProbe'}
        if($ActionPoses){$flags+='-FrontierPoseAudit'}
        $begin=Get-Date
        $run=Start-Process -FilePath $exe -WorkingDirectory (Split-Path -Parent $exe) -ArgumentList $flags -WindowStyle Hidden -PassThru
        if (!$run.WaitForExit(150000)){ $run.Kill(); throw "Camera timeout $pilot" }
        $report=[IO.File]::ReadAllText($log)
        if ($run.ExitCode -ne 0 -or (Get-Item $log).LastWriteTime -lt $begin -or
            $report -notmatch "FRONTIER_RIG class=$pilot .*gun=$($expected[$pilot]) profile=1" -or
            !$report.Contains("FRONTIER_CAMERA PASS map=$id role=$pilot") -or
            $report -match '(?m)^Log\w+: Error: |Fatal error:|Ensure condition failed|TravelFailure|FRONTIER_RIG missing'){
            throw "Failed field check for class $pilot. Check $log"
        }
        foreach ($camera in 'Top','Shoulder','Eyes'){
            $png=Join-Path $Output "Saved\Screenshots\Windows\Map$id-$camera.png"
            if (!(Test-Path -LiteralPath $png) -or (Get-Item $png).LastWriteTime -lt $begin -or (Get-Item $png).Length -lt 4096){
                throw "Missing field shot $png"
            }
        }
        if($WeaponFX) {
            $metal=if($pilot -eq 3){'0'}else{'[1-9][0-9]*'}
            $mist=if($pilot -eq 3){0}else{1}
            $paths=if($pilot -eq 3){'[1-9][0-9]*'}else{'0'}
            $rotor=if($pilot -eq 4){'9\.09'}else{'0\.00'}
            $weaponName=[regex]::Escape($expected[$pilot])
            if($report.Contains('FRONTIER_AMMO FAIL') -or
                $report -notmatch "FRONTIER_AMMO PASS role=$pilot weapon=$weaponName frame=40 triggers=[1-9]\d* paths=$paths cases=$metal fps=[01] rotor_cm=$rotor"){
                throw "Failed ammunition, beam or rotary muzzle check for class $pilot. Check $log"
            }
            if($report -notmatch "FRONTIER_DISCHARGE role=$pilot frame=20 shots=\d+ active=1" -or
                $report -notmatch "FRONTIER_DISCHARGE role=$pilot frame=40 shots=[1-9]\d* active=0 cases=$metal vapor=[01] flash=1" -or
                $report -notmatch "FRONTIER_DISCHARGE role=$pilot frame=60 shots=[1-9]\d* active=0 cases=$metal vapor=$mist flash=0"){
                throw "Failed activation, muzzle, ejection or vapor probe for class $pilot. Check $log"
            }
            Write-Output "PASS class=$pilot weapon FX and activation"
        }
        if($ActionPoses) {
            foreach($camera in 'Shoulder','Eyes'){
                $first=[int]($camera -eq 'Eyes')
                $frame=25+20*$first
                $distinct=@{}
                foreach($action in 'Power','Extract','Insert','Ready'){
                    $png=Join-Path $Output "Saved\Screenshots\Windows\Map$id-$camera-$action.png"
                    if (!(Test-Path -LiteralPath $png) -or (Get-Item $png).LastWriteTime -lt $begin -or (Get-Item $png).Length -lt 4096){
                        throw "Missing $action pose in $camera for class $pilot"
                    }
                    if (!$report.Contains("FRONTIER_POSE PASS class=$pilot frame=$frame eyes=$first ")) {
                        throw "Failed $camera $action pose alignment in $log"
                    }
                    $distinct[(Get-FileHash -LiteralPath $png).Hash]=$true
                    $frame+=4
                }
                if($distinct.Count -ne 4){throw "Duplicate $camera frames in $log"}
            }
            Write-Output "PASS class=$pilot 8 operator poses"
        }
        Write-Output "PASS map=$id class=$pilot gun=$($expected[$pilot]) all cameras"
    }
    return
}
if ($Route) {
    # Cooked meshes need a graphics device, even when running without a window.
    # Skip drawing the world, not the RHI or the mission/character simulation.
    foreach ($id in $Maps) {
        if ($id -lt 1 -or $id -gt 21){throw "Invalid map $id"}
        $level=if ($id -eq 1){'MapOne'}else{'RedArsenal'}
        $pilot=if($ForcePilot -ge 0){$ForcePilot}else{($id-1)%6}
        $log=Join-Path $Output "Route-$id.log"
        $flags=@("/Game/Maps/$($level)?Pilot=$($pilot)?Mission=$($id)?Launch",
            '-FrontierVerify','-FrontierRoute','-FrontierFlightTest','-FrontierCombat','-seconds=1800',
            '-dx11','-ResX=640','-ResY=360','-NoVSync','-ExecCmds="showflag.Rendering 0"',('-abslog="'+$log+'"'))+$common
        if ($KitTrial -ge 0) { $flags+="-FrontierKitTrial=$KitTrial" }
        if ($PressureQA) {
            if ($KitTrial -ne 1){throw 'Pressure requires a full equipped trial.'}
            $flags+='-FrontierPressureQA'
        }
        $begin=Get-Date
        $run=Start-Process -FilePath $exe -WorkingDirectory (Split-Path -Parent $exe) -ArgumentList $flags -WindowStyle Hidden -PassThru
        if (!$run.WaitForExit(240000)){ $run.Kill(); throw "Route timeout $id" }
        if ($run.ExitCode -ne 0 -or !(Test-Path -LiteralPath $log) -or (Get-Item $log).LastWriteTime -lt $begin){
            throw "Check route $id, exit code $($run.ExitCode)"
        }
        $report=[IO.File]::ReadAllText($log)
        $pass=[regex]::Match($report,"FRONTIER_ROUTE PASS map=$id role=$pilot frame=(\d+) deaths=(\d+) sectors=(\d+) jobs=(\d+) deck=(\d+) distance_m=([0-9.]+) max_step_cm=([0-9.]+) plans=(\d+)")
        $retries=[regex]::Matches($report,"FRONTIER_ROUTE respawn map=$id count=").Count
        if ($KitTrial -ge 0 -and (!$report.Contains("FRONTIER_KIT_TRIAL mode=$KitTrial role=$pilot deaths=$retries ") -or !$report.Contains("FRONTIER_TRIAL_BUILD map=$id role=$pilot level="))){
            throw "Kit trial did not complete on map $id"
        }
        if (!$pass.Success -or $retries -ne [int]$pass.Groups[2].Value -or
            ($id -eq 16 -and $pass.Groups[5].Value -ne '2') -or
            $report -match '(?m)^Log\w+: Error: |Fatal error:|Ensure condition failed|TravelFailure|FRONTIER_CREATURE missing|FRONTIER_TRAVERSE'){
            throw "Failed route $id. Check $log"
        }
        foreach ($needle in @("FRONTIER_FLIGHT END map=$id pickup=0 skipped=0","FRONTIER_ROUTE arena map=$id ",
            "FRONTIER_FLIGHT END map=$id pickup=1 skipped=0",'FRONTIER_CREATURE rigs=48 frames=51',
            "FRONTIER_SHARED PASS map=$id pilots=1 worlds=1 landings=1 exits=1 mvp=1",
            "FRONTIER_MVP map=$id id=1 role=$pilot score=[0-9.]+ players=1 win=1")) {
            if ([regex]::Matches($report,$needle).Count -ne 1) {throw "Expected once: $needle"}
        }
        # Watch campaign events across respawns. Boss arrival (5) or victory
        # (6) may replace a pending reply. Neither event can be played twice.
        $events = [regex]::Matches($report,"FRONTIER_RADIO map=$id cue=(\d+)") |
            ForEach-Object { [int]$_.Groups[1].Value } | Where-Object { $_ -ge 5 }
        if (($events -join ',') -notmatch '^7,(8,)?5,9,(10,)?6$') {
            throw "Unexpected story order on map $id ($events). Check $log"
        }
        # Includes startup and shutdown. Compare the same set of maps on the same host.
        Write-Output $pass.Value
        if ($null -ne $run.TotalProcessorTime) {
            Write-Output ('FRONTIER_PROCESS map={0} frames={1} cpu_ms={2} elapsed_ms={3}' -f $id,$pass.Groups[1].Value,
                [int]$run.TotalProcessorTime.TotalMilliseconds,[int]($run.ExitTime-$run.StartTime).TotalMilliseconds)
        }
    }
    return
}
$flags=@('/Game/Maps/RedArsenal','-FrontierMenuTest','-DeckFlow','-FrontierShowLock','-seconds=15','-ResX=1280','-ResY=720',('-abslog="'+$log+'"'))+$common
if($PSBoundParameters.ContainsKey('PoseTime')){
    $flags+='-FrontierPoseTime='+$PoseTime.ToString([Globalization.CultureInfo]::InvariantCulture)
}
if($Armory){
    $log=Join-Path $Output $(if ($DX11){'Armory11.log'}else{'Armory.log'})
    $flags=@('/Game/Maps/RedArsenal','-FrontierMenuTest','-DeckFlow','-ArmoryProbe','-seconds=6',
        '-ResX=1920','-ResY=1080',('-abslog="'+$log+'"'))+$common
}
if($DX11){$flags+='-dx11'}
$begin=Get-Date
$run=Start-Process -FilePath $exe -WorkingDirectory (Split-Path -Parent $exe) -ArgumentList $flags -WindowStyle Hidden -PassThru
if(!$run.WaitForExit(240000)){ $run.Kill(); throw "Windows game timed out. Check $log" }
if($run.ExitCode -ne 0 -or !(Test-Path -LiteralPath $log) -or (Get-Item $log).LastWriteTime -lt $begin){
    throw "Windows game failed or did not log. Exit $($run.ExitCode). Check $log"
}
$txt=[IO.File]::ReadAllText($log)
if ($txt -match 'FRONTIER_MENU_TEST FAIL[^\r\n]*'){throw "$($Matches[0]). Check $log"}
if ($PilotAudio -and !$txt.Contains('FRONTIER_PILOT_AUDIO PASS')){throw "Pilot voice playback failed. Check $log"}
if ($PilotAudio -and !$txt.Contains('FRONTIER_EVENT_AUDIO PASS map=15 cue=8')){throw "Story response missing. Check $log"}
if ($PilotAudio) {
    foreach ($caller in 0..5) {
        if (!$txt.Contains("FRONTIER_CREW_AUDIO PASS caller=$caller partner=")){throw "No crew reply for class $caller in $log"}
    }
}
if($txt -match '(?m)^Log\w+: Error: |Fatal error:|Ensure condition failed|TravelFailure|FRONTIER_MENU_TEST FAIL|Failed to compile Material|Failed to find shader') {
    throw "Windows content error. Check $log"
}
if ($txt.Contains('FRONTIER_RIG missing catalog profile')){throw "Failed to bind the new weapon. Check $log"}
if ($Armory) {
    $labels=[regex]::Matches($txt,'FRONTIER_INSPECTION_SHOT model=(\w+) kind=(\d+) grade=(\d+) zoom=([0-9.]+) yaw=([0-9.]+) catalog=(\d+)')
    $shots=@(Get-ChildItem (Join-Path $Output 'Saved\Screenshots\Windows') -Filter 'ScreenShot*.png' -File |
        Where-Object {$_.LastWriteTime -ge $begin -and $_.Length -gt 0} | Sort-Object Name)
    if (!$txt.Contains('FRONTIER_INSPECTION PASS') -or $labels.Count -ne 11 -or $shots.Count -ne 11){
        throw "Expected 11 weapon checks and screenshots. Check $log"
    }
    Add-Type -AssemblyName System.Drawing
    for ($i=0;$i -lt 11;$i++){
        if ($i -lt 9 -and [int]$labels[$i].Groups[2].Value -ne $i){throw "Missing family $i"}
        $bmp=[System.Drawing.Bitmap]::new($shots[$i].FullName)
        try {
            if ($bmp.Width -ne 1920 -or $bmp.Height -ne 1080){throw 'Expected 1920 x 1080'}
            $bright=0
            for($y=272;$y -lt 838;$y+=8){
                for($x=230;$x -lt 1690;$x+=8){
                    $c=$bmp.GetPixel($x,$y)
                    if ($c.R+$c.G+$c.B -gt 330){$bright++}
                }
            }
            if($bright -lt 90){throw "Empty weapon capture $($shots[$i].Name)"}
            Write-Output "$($labels[$i].Value) $($shots[$i].Name) highlights=$bright"
        } finally { $bmp.Dispose() }
    }
    Write-Output "PASS armory. 9 families, 6 grades, orbit, zoom and owned copy"
    return
}
foreach($token in 'FRONTIER_PORTRAIT proxy=0','FRONTIER_BREACHER portrait=1024x1536','FRONTIER_MENU_TEST PASS','FRONTIER_CREATURE rigs=48','FRONTIER_MENU_SHOT frame=61 medic','FRONTIER_MENU_SHOT frame=67 classes'){
    if(!$txt.Contains($token)){throw "Missing $token in $log"}
}
$count=[regex]::Matches($txt,'FRONTIER_MENU_SHOT frame=').Count
if($count -ne 41){throw "Expected 41 views, got $count in $log"}
if($MobilePreview -and [regex]::Matches($txt,'FRONTIER_MOBILE_VIEW ').Count -ne 41){throw "Missing mobile views in $log"}
if($txt -match 'FRONTIER_SURFACE missing|Failed to compile Material|Missing cached shadermap for M_Operator'){throw "Missing character surface in $log"}
foreach ($key in 'combatFx','debriefPL','debriefEmpty','debriefError','technicianDetail','breacherDetail') {
    if ($txt -notmatch "FRONTIER_MENU_SHOT frame=\d+ $key\b"){throw "Missing $key in $log"}
}
# Successful button presses alone do not catch an empty scene capture. Sample the
# fixed 720p test poses from helmet to boots. Limits separate the current six
# armours from their unoccupied hangars and the isolated floating weapon case.
$frames=@([regex]::Matches($txt,'FRONTIER_MENU_SHOT frame=\d+ (\w+)') | ForEach-Object {$_.Groups[1].Value})
$shots=@(Get-ChildItem (Join-Path $Output 'Saved\Screenshots\Windows') -Filter 'ScreenShot*.png' -File |
    Where-Object {$_.LastWriteTime -ge $begin -and $_.Length -gt 0} | Sort-Object Name)
if ($shots.Count -ne $count -or $frames.Count -ne $count){throw "Missing screenshots from this run. Check $log"}
Add-Type -AssemblyName System.Drawing
foreach ($key in 'home','recon','assault','medic','classes','breacher'){
    $i=[array]::IndexOf($frames,$key)
    if ($i -lt 0){throw "Missing portrait view $key"}
    $bmp=[System.Drawing.Bitmap]::new($shots[$i].FullName)
    try {
        if ($bmp.Width -ne 1280 -or $bmp.Height -ne 720){throw 'Expected 1280 x 720 for the roster probe'}
        # A cool-coloured suit need not contain any red highlights. Require
        # spatial detail at both body and helmet height, plus a solid lower body.
        $dark=0; $contrast=0; $legs=0; $head=0
        for($y=165;$y -lt 525;$y+=4){
            for($x=525;$x -lt 617;$x+=4){
                $c=$bmp.GetPixel($x,$y)
                if ($c.R+$c.G+$c.B -lt 220){$dark++; if($y -gt 350){$legs++}}
                $next=$bmp.GetPixel($x+4,$y)
                $delta=[Math]::Abs([int]$c.R-$next.R)+[Math]::Abs([int]$c.G-$next.G)+[Math]::Abs([int]$c.B-$next.B)
                if ($delta -gt 52){$contrast++; if($y -lt 235){$head++}}
            }
        }
        $minLegs=if($key -eq 'home'){300}else{540}
        if ($dark -lt 900 -or $legs -lt $minLegs -or $contrast -lt 350 -or $head -lt 47){
            throw "Check roster image $($shots[$i].FullName) ($key, dark=$dark, detail=$contrast, head=$head, legs=$legs)"
        }
    } finally { $bmp.Dispose() }
}
foreach ($pair in @(@('classes','technicianDetail'),@('breacher','breacherDetail'))){
    $wide=[System.Drawing.Bitmap]::new($shots[[array]::IndexOf($frames,$pair[0])].FullName)
    $near=[System.Drawing.Bitmap]::new($shots[[array]::IndexOf($frames,$pair[1])].FullName)
    try {
        $changed=0
        for($y=130;$y -lt 530;$y+=8){
            for($x=430;$x -lt 730;$x+=8){
                $a=$wide.GetPixel($x,$y)
                $b=$near.GetPixel($x,$y)
                if([Math]::Abs([int]$a.R-$b.R)+[Math]::Abs([int]$a.G-$b.G)+[Math]::Abs([int]$a.B-$b.B) -gt 54){$changed++}
            }
        }
        if($changed -lt 240){throw "Close-up failed to reframe $($pair[0]), $changed changed samples"}
    } finally { $near.Dispose();$wide.Dispose() }
}
Write-Output "PASS cooked Windows game, $count UI views, 6 portraits, 2 detail cameras, 48 rigs, code $($run.ExitCode)"
