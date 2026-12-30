# Runs in UE Editor by default, using an isolated -UserDir. -Package selects an existing development fixture.
# .\Tools\CheckCoop.ps1 -UI -MobilePreview
# .\Tools\CheckCoop.ps1 -UI -Travel
# .\Tools\CheckCoop.ps1 -Life
# .\Tools\CheckCoop.ps1 -Commands
# .\Tools\CheckCoop.ps1 -Identity -Headless -Maps ((1..15)+(17..21)) -Size 3
# .\Tools\CheckCoop.ps1 -Identity -Solo -MobilePreview -Maps 1,2,6
# .\Tools\CheckCoop.ps1 -Props -Headless -Maps 1,4,6
# .\Tools\CheckCoop.ps1 -Route -Headless -Replay -Maps 1,4,6,15
# .\Tools\CheckCoop.ps1 -Route -Maps 1,4,15 -Size 1,2,3 -ForcePilot 1
[CmdletBinding()]
param(
    [string]$Package,
    [string]$Output,
    [switch]$UI,
    [switch]$Travel,
    [ValidateSet('Arrival','Pay','Forfeit','Timeout')][string]$Outcome='Arrival',
    [switch]$Life,
    [switch]$Route,
    [switch]$Headless,
    [switch]$Replay,
    [switch]$Commands,
    [switch]$Props,
    [switch]$Identity,
    [switch]$Solo,
    [switch]$Limited,
    [ValidateNotNullOrEmpty()][ValidateRange(1,21)][ValidateScript({$_ -ne 16})][int[]]$Maps=(1..15)+(17..21),
    [ValidateNotNullOrEmpty()][ValidateRange(1,3)][int[]]$Size=@(3),
    [ValidateRange(0,5)][int]$ForcePilot=1,
    [ValidateRange(-1,8)][int]$CampaignKit=-1,
    [switch]$MobilePreview
)
$ErrorActionPreference='Stop'
if ($Commands) {$Headless=$true}
if ($Replay -and (!$Route -or !$Headless)) {throw '-Replay requires -Route -Headless.'}
if ($Headless -and ($UI -or $Life)) {throw 'UI and life overlay probes require a view.'}
if (@(@($UI,$Life,$Route,$Commands,$Props,$Identity) | Where-Object {$_}).Count -ne 1) {throw 'Choose exactly one of -UI, -Life, -Route, -Commands, -Identity or -Props.'}
if ($Solo -and !$Identity) {throw '-Solo requires -Identity.'}
if ($Travel -and !$UI) {throw '-Travel requires -UI.'}
if ($Outcome -ne 'Arrival' -and !$Travel) {throw '-Outcome requires -UI -Travel.'}
if ($Limited -and !$Route) {throw '-Limited requires -Route.'}
$root=Split-Path -Parent $PSScriptRoot
$editorMode=!$Package
if ($editorMode) {
    $project=Join-Path $root 'Frontier.uproject'
    $engine=if($env:FRONTIER_ENGINE){$env:FRONTIER_ENGINE}else{Join-Path $env:USERPROFILE 'Epic Games\UE_5.9\Engine'}
    $exe=Join-Path $engine 'Binaries\Win64\UnrealEditor-Cmd.exe'
    if (!(Test-Path -LiteralPath $exe -PathType Leaf)) {throw "Set FRONTIER_ENGINE to the UE Engine directory. Missing $exe"}
}
if (!$Output) {$Output=Join-Path $root 'Saved\WindowsQA\Coop'}
if (!$editorMode) { $Package=$ExecutionContext.SessionState.Path.GetUnresolvedProviderPathFromPSPath($Package) }
$Output=$ExecutionContext.SessionState.Path.GetUnresolvedProviderPathFromPSPath($Output)
if (!$editorMode) {
$exe=Join-Path $Package 'Frontier\Binaries\Win64\Frontier.exe'
if (!(Test-Path -LiteralPath $exe -PathType Leaf)) {throw "Missing $exe"}
$packs=Get-ChildItem -LiteralPath (Join-Path $Package 'Frontier\Content\Paks') -Filter '*.pak' -File
if (!$packs) {throw "Missing cooked content in $Package"}
}

$ini='-ini:Engine:[HTTP]:bEnableHttp=False,[HTTP]:bUseNullHttp=True'
if ($MobilePreview) {
    $ini+=',[/Script/Engine.Engine]:MediumFontName=/Engine/EngineFonts/Roboto.Roboto,[/Script/Engine.Engine]:SmallFontName=/Engine/EngineFonts/Roboto.Roboto'
}
$common=@('-unattended','-nosplash','-NoSound','-benchmark','-fps=30','-windowed','-RenderOffscreen',
    '-NoP4','-NoCrashDialog','-NoLoadingScreen','-NoCrashReportClient','-NoOnlineSubsystem','-NoEOS','-NoNetwork',
    '-NoAnalytics','-NoEpicPortal','-NoSendAnalytics','-NoScreenMessages','-NoLogTimes','-forcelogflush',
    '-DisablePlugins=RuntimeTelemetry,StudioTelemetry,EditorTelemetry,HttpInsights,OnlineSubsystemEOS,EOSShared,EOSVoiceChat,ModelContextProtocol,AIAssistant,LauncherChunkInstaller,Sentry',
    $ini,'-dx11','-NoVSync')
if ($MobilePreview) {$common+='-FrontierMobileQA'}
if ($Headless) {
    $common=@($common | Where-Object {$_ -notin '-dx11','-RenderOffscreen','-windowed'})
    $common+=@('-nullrhi','-FrontierHeadless')
    if ($Replay) {$common+='-FrontierReplayCommands'}
}

function Invoke-FrontierCoopCase {
    param([string]$Name,[string[]]$Options,[string]$PassPattern,[int]$MinFrames=0,[int]$Mission=0,[int]$PartySize=0,[string]$Profile)
    $out=Join-Path $Output $Name
    [void][IO.Directory]::CreateDirectory($out)
    $log=Join-Path $out 'Test.log'
    if (!$Profile) {$Profile=$out}
    [void][IO.Directory]::CreateDirectory($Profile)
    $flags=$Options+$common+@(('-UserDir="'+$Profile+'"'),('-abslog="'+$log+'"'))
    $begin=[DateTime]::UtcNow
    if ($editorMode) {
        $flags=@(('"'+$project+'"'),$flags[0],'-game','-NoTurnkey','-NoAutoSDK','-NoRemoteShaderCompile','-NoXGE',
            '-NoUBA','-NoMessaging','-NoDependsGathering','-Multiprocess','-corelimit=4','-DDC=(EnginePak=InstalledEnginePak,Local)','-NoSharedDDC','-NoZen',
            '-ini:Engine:[DevOptions.Shaders]:bAllowAsynchronousShaderCompiling=False')+$flags[1..($flags.Count-1)]
        if (!$Headless -and $MobilePreview) {$flags+=@('-FeatureLevelES31','-MobilePreview','-PreviewFeatureLevel=ES3_1')}
    }
    $run=Start-Process -FilePath $exe -WorkingDirectory (Split-Path -Parent $exe) -ArgumentList $flags -WindowStyle Hidden -PassThru
    if (!$run.WaitForExit(600000)) {
        $run.Kill()
        $run.WaitForExit()
        throw "Timeout $Name. Check $log"
    }
    if ($run.ExitCode -ne 0 -or !(Test-Path -LiteralPath $log -PathType Leaf) -or
        (Get-Item -LiteralPath $log).LastWriteTimeUtc -lt $begin) {
        throw "$Name failed or stale log, exit $($run.ExitCode). Check $log"
    }
    $report=[IO.File]::ReadAllText($log)
    $errorPattern='(?im)^Log\w+: (?:Error|Fatal):|Fatal error:|Ensure condition failed|TravelFailure|FRONTIER_(?:CREATURE|RIG) missing|FRONTIER_\w+ FAIL\b|FRONTIER_TRAVERSE|Failed to compile Material|Failed to find shader'
    $problem=[regex]::Match($report,$errorPattern)
    if ($problem.Success) {throw "Failure $($problem.Value) in $log"}
    $pass=[regex]::Matches($report,$PassPattern)
    if ($pass.Count -ne 1) {throw "Expected one success for $Name. Check $log"}
    if ($Headless -and $report -notmatch 'FRONTIER_HEADLESS detached map=\d+ controllers=0 players=0') {
        throw "Local player not detached. Check $log"
    }
    if ($PartySize -gt 0) {
        $startMap=if ($Mission -gt 0) {$Mission} else {4}
        $drill=[int]($Mission -gt 0 -and !$Limited)
        if ([regex]::Matches($report,"FRONTIER_CREW start map=$startMap size=$PartySize drill=$drill\b").Count -ne 1) {
            throw "Incorrect crew size, map or drill mode. Check $log"
        }
    }
    if ($Mission -gt 0) {
        $win=[int](!$pass[0].Value.StartsWith('FRONTIER_LIMIT '))
        $awards=[regex]::Matches($report,"FRONTIER_MVP map=$Mission id=(\d+) role=\d+ score=[0-9.]+ players=$PartySize win=$win\b")
        $members=[regex]::Matches($report,'FRONTIER_CONTRIBUTION id=(\d+) [^\r\n]*eligible=1')
        $ids=@($members | ForEach-Object {$_.Groups[1].Value} | Sort-Object -Unique)
        $observer=$Limited -and $pass[0].Value.StartsWith('FRONTIER_LIMIT observer')
        if ([regex]::Matches($report,"FRONTIER_SHARED map=$Mission pilots=$PartySize builds=1 separateKits=1 duplicateFrame=0").Count -ne 1 -or
            (!$observer -and ($awards.Count -ne 1 -or $ids.Count -ne $PartySize -or $members.Count -ne $PartySize -or
            $awards[0].Groups[1].Value -notin $ids))) {
            throw "Expected a single world, distinct pilots and exactly one eligible MVP in $log"
        }
        if ($win -and [regex]::Matches($report,"FRONTIER_SHARED PASS map=$Mission pilots=$PartySize worlds=1 landings=1 exits=1 mvp=$($awards[0].Groups[1].Value)\b").Count -ne 1) {
            throw "Shared mission did not close once in $log"
        }
        $durability=@(100,100,140,170)[$PartySize]
        if ([regex]::Matches($report,"FRONTIER_DURABILITY PASS map=$Mission size=$PartySize percent=$durability\b").Count -ne 1) {
            throw "Unexpected enemy HP or armor, expected $durability% in $log"
        }
        $stages=[regex]::Matches($report,"FRONTIER_COOP_STAGE map=$Mission stage=(\d+)\b") |
            ForEach-Object {$_.Groups[1].Value}
        if ($observer) {
            if ($PartySize -lt 2 -or $pass[0].Value -notmatch "size=$PartySize stage=$(@($stages).Count) ownerLives=0 rewards=0" -or
                $report.Contains('FRONTIER_MVP ') -or $report -notmatch "FRONTIER_BOT_PROBE map=$Mission won=[01] ticks=[1-9][0-9]*" -or
                $report.Contains('FRONTIER_COOP_PAYOUT')) {throw "Invalid local spectator exit in $log"}
            Write-Output "OBSERVER EXIT $Name $($pass[0].Value)"
            return
        }
        if ($Limited -and $pass[0].Value.StartsWith('FRONTIER_LIMIT defeat')) {
            if ($pass[0].Value -notmatch "size=$PartySize stage=$(@($stages).Count) lives=0 rewards=0") {
                throw "Inconsistent team defeat in $log"
            }
            Write-Output "DEFEAT $Name $($pass[0].Value)"
            return
        }
        if (($stages -join ',') -ne '1,2,3') {throw "Expected checkpoints 1,2,3 in order once each. Check $log"}
        $objects=[regex]::Matches($report,"FRONTIER_OBJECTS map=$Mission stage=(\d+) bytes=([1-9]\d+)\b") |
            ForEach-Object {$_.Groups[1].Value}
        if (($objects -join ',') -ne '1,2,3') {throw "Expected three validated checkpoint object sets. Check $log"}
        foreach ($needle in "FRONTIER_FLIGHT END map=$Mission pickup=0 skipped=0",
                "FRONTIER_ROUTE arena map=$Mission ","FRONTIER_FLIGHT END map=$Mission pickup=1 skipped=0") {
            if ([regex]::Matches($report,$needle).Count -ne 1) {throw "Expected one $needle in $log"}
        }
        if ($Headless) {
            $proof=[regex]::Match($report,"FRONTIER_HEADLESS PASS map=$Mission frames=(\d+) shots=(\d+) duplicateChecks=(\d+) panels=(\d+)")
            if (!$proof.Success -or [int]$proof.Groups[2].Value -le 0 -or
                ($Replay -and [int]$proof.Groups[3].Value -lt [int]$proof.Groups[1].Value) -or
                ($Replay -and $Mission -in 1,4,6 -and [int]$proof.Groups[4].Value -le 0) -or
                [regex]::Matches($report,'FRONTIER_FLIGHT END [^\r\n]*view=0').Count -ne 2) {
                throw "No proof of controllerless combat or command replay. Check $log"
            }
            Write-Output $proof.Value
        }
        Write-Output "PASS $Name stages=1,2,3 $($pass[0].Value)"
    }
    else {
        if (!$MinFrames) {Write-Output "PASS $Name $($pass[0].Value)";return}
        $screens=Join-Path $out 'Saved\Screenshots\Windows'
        if($editorMode){$screens+='Editor'}
        $shots=@(Get-ChildItem -LiteralPath $screens -Filter '*.png' -File |
            Where-Object {$_.LastWriteTimeUtc -ge $begin -and $_.Length -gt 4096})
        if ($shots.Count -lt $MinFrames) {throw "Only $($shots.Count) valid new images for $Name, expected at least $MinFrames. Check $log"}
        Write-Output "PASS $Name frames=$($shots.Count) $($pass[0].Value)"
    }
}

if ($Commands) {
    Invoke-FrontierCoopCase 'Commands' @('/Game/Maps/RedArsenal?Pilot=1?Mission=4?Launch',
        '-FrontierVerify','-FrontierCommandProbe','-seconds=5') 'FRONTIER_COMMAND PASS controllers=0 shots=1 move=1 power=1 kits=1,1,1 idle=1'
}
elseif ($Identity) {
    $sizes=if ($Solo) {0} else {$Size}
    foreach ($count in $sizes) {
        foreach ($map in $Maps) {
            $level=if ($map -eq 1) {'MapOne'} else {'RedArsenal'}
            $id="Identity-$count-$map"
            $profile=Join-Path $Output "$id-Profile"
            $digest=$null
            foreach ($pass in 0,1) {
                $argsForCase=@("/Game/Maps/$($level)?Pilot=$($ForcePilot)?Mission=$($map)?Launch",
                    '-FrontierVerify','-FrontierIdentityTest','-FrontierTraversalTest','-seconds=2','-ResX=640','-ResY=360')
                if ($count) {$argsForCase+="-FrontierCoopTest=$count"}
                if ($pass) {$argsForCase+='-FrontierIdentityRead'}
                $pattern="FRONTIER_IDENTITY PASS map=$map size=$count read=$pass (records=\d+ fresh=\w+ changed=\w+)"
                Invoke-FrontierCoopCase "$id-$pass" $argsForCase $pattern -Profile $profile
                $log=[IO.File]::ReadAllText((Join-Path $Output "$id-$pass\Test.log"))
                foreach ($probe in 'JUMP_AUDIT','TRAVERSAL_AUDIT','WORLD_RESTORE') {
                    if ([regex]::Matches($log,"FRONTIER_$probe PASS map=$map\b").Count -ne 1) {
                        throw "Missing $probe in $id-$pass"
                    }
                }
                $manifest=[regex]::Match($log,$pattern).Groups[1].Value
                if ($pass -and $manifest -cne $digest) {throw "World mismatch $id"}
                $digest=$manifest
            }
        }
    }
}
elseif ($Props) {
    foreach ($map in $Maps) {
        $level=if ($map -eq 1) {'MapOne'} else {'RedArsenal'}
        Invoke-FrontierCoopCase "Props-$map" @("/Game/Maps/$($level)?Pilot=$($ForcePilot)?Mission=$($map)?Launch",
            '-FrontierVerify','-FrontierRescueTest','-seconds=2','-ResX=640','-ResY=360') "FRONTIER_RESCUE PASS map=$map role=$ForcePilot\b[^\r\n]*"
    }
}
elseif ($UI -and $Travel) {
    $argsUI=@('/Game/Maps/RedArsenal','-FrontierLobbyTest','-FrontierCrewTravel','-seconds=26',
        '-ResX=1280','-ResY=720')
    if ($Outcome -ne 'Arrival') {$argsUI+="-FrontierCrew$Outcome"}
    $case="Travel-$Outcome"
    Invoke-FrontierCoopCase $case $argsUI 'FRONTIER_LOBBY PASS transfer=1\b[^\r\n]*' 9 0 3
    $logUI=[IO.File]::ReadAllText((Join-Path $Output "$case\Test.log"))
    if ($Outcome -eq 'Pay' -and ($logUI -notmatch 'FRONTIER_SETTLEMENT PASS owner=1 duplicate=0 mvp=2 profiles=3 chests=3 conflict=1' -or
        $logUI -notmatch 'FRONTIER_CREW_SHOT frame=\d+ mvp' -or
        [regex]::Matches($logUI,'FRONTIER_MVP map=4 id=2 ').Count -ne 1 -or
        $logUI -notmatch 'FRONTIER_COOP_PAYOUT size=3 owner=5 saved=1 guests=2')) {throw 'Expected three distinct payouts.'}
    if ($Outcome -in 'Forfeit','Timeout') {
        $flag=[int]($Outcome -eq 'Timeout')
        if ($logUI -notmatch "FRONTIER_FORFEIT PASS timeout=$flag " -or $logUI.Contains('FRONTIER_COOP_PAYOUT')) {
            throw 'Invalid penalty or premature settlement.'
        }
    }
}
elseif ($UI) {
    Invoke-FrontierCoopCase 'UI' @('/Game/Maps/RedArsenal','-FrontierLobbyTest','-seconds=6',
        '-ResX=1280','-ResY=720') 'FRONTIER_LOBBY PASS\b[^\r\n]*' 6
    if (![IO.File]::ReadAllText((Join-Path $Output 'UI\Test.log')).Contains('FRONTIER_WATCH lobby=1 channels=8 formats=5')) {
        throw 'Missing coverage for the Windows local match screen.'
    }
}
elseif ($Life) {
    $lifeArgs=@('/Game/Maps/RedArsenal?Pilot=1?Mission=4?Launch','-FrontierVerify',
        '-FrontierCoopTest=3','-FrontierCrewLife','-seconds=21','-ResX=1280','-ResY=720')
    $proof='FRONTIER_CREW_LIFE PASS lives=0 retries=2 guest_idle_hit=1 checkpoint=1 observer=1 control=1 guest_rejoin=1 '
    Invoke-FrontierCoopCase 'Life' $lifeArgs ($proof+'wipe=3 rewards=0\b') 7 0 3
    Invoke-FrontierCoopCase 'ObserverExit' ($lifeArgs+'-FrontierCrewObserverExit') ($proof+'guest_timeout=1 exit=1 rewards=0\b') 6 0 3
    foreach($case in 'Life','ObserverExit') {
        $report=[IO.File]::ReadAllText((Join-Path $Output "$case\Test.log"))
        $exitTest=$case -eq 'ObserverExit'
        if ($report.Contains('FRONTIER_COOP_PAYOUT') -or
            !$report.Contains('FRONTIER_WATCH cycle=1 persistent=1 control=0') -or
            ($exitTest -and (!$report.Contains('FRONTIER_WATCH deferred=1 requeue=1 premature=0') -or $report.Contains('FRONTIER_MVP '))) -or
            (!$exitTest -and [regex]::Matches($report,'FRONTIER_MVP map=4 [^\r\n]*players=3 win=0\b').Count -ne 1) -or
            $report -notmatch 'FRONTIER_CREW_SHOT frame=294 observer\b' -or
            $report -notmatch 'FRONTIER_CREW_SHOT frame=300 observer-status\b') {throw "Invalid spectator result in $case."}
    }
    $probeProfile=Join-Path $Output ('C9Bots-'+[guid]::NewGuid().ToString('N'))
    $probeArgs=@('/Game/Maps/RedArsenal?Pilot=1?Mission=6?Launch','-FrontierVerify',
        '-FrontierBotPersistence','-seconds=16','-ResX=640','-ResY=360')
    Invoke-FrontierCoopCase 'BotSaved' $probeArgs 'FRONTIER_BOT_SAVED PASS waiting=2 rewards=0\b' -Profile $probeProfile
    Invoke-FrontierCoopCase 'BotResume' ($probeArgs+'-FrontierBotResume') 'FRONTIER_BOT_RESUME PASS won=1 lost=1 chests=1 duplicate=0 deaths=3\b' -Profile $probeProfile
    $resumed=[IO.File]::ReadAllText((Join-Path $Output 'BotResume\Test.log'))
    if ([regex]::Matches($resumed,'FRONTIER_BOT_RESULT map=1 won=1\b').Count -ne 1 -or
        [regex]::Matches($resumed,'FRONTIER_BOT_RESULT map=15 won=0\b').Count -ne 1) {
        throw 'Expected one real victory and one defeat in restored bot battles.'
    }
}
else {
    foreach ($count in $Size) {
        foreach ($map in $Maps) {
            $level=if ($map -eq 1) {'MapOne'} else {'RedArsenal'}
            $options=@("/Game/Maps/$($level)?Pilot=$($ForcePilot)?Mission=$($map)?Launch",'-FrontierVerify',
                '-FrontierRoute','-FrontierFlightTest','-FrontierCombat',"-FrontierCoopTest=$count",
                '-seconds=1800','-ResX=640','-ResY=360','-ExecCmds="showflag.Rendering 0"')
            if ($Headless) {$options=@($options | Where-Object {$_ -notlike '-ExecCmds=*'})}
            if ($CampaignKit -ge 0) {$options+=@('-FrontierKitTrial=1',"-FrontierCampaignKit=$CampaignKit")}
            if ($Limited) {
                Invoke-FrontierCoopCase "Limit-$count-$map-$ForcePilot" $options "FRONTIER_(?:LIMIT (?:defeat|observer)|ROUTE PASS) map=$map\b[^\r\n]*" 0 $map $count
            }
            else {
                $options+='-FrontierCoopDrill'
                Invoke-FrontierCoopCase "Route-$count-$map-$ForcePilot" $options "FRONTIER_ROUTE PASS map=$map role=$ForcePilot\b[^\r\n]*" 0 $map $count
            }
        }
    }
}
