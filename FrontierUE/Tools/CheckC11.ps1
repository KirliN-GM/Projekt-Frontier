# Local UE process harness. Profiles, mailboxes and transient caches are unique
# per suite. No package, installed client, phone, Epic login or public socket.
[CmdletBinding()]
param(
    [ValidateRange(1,21)][int]$Map=1,
    [ValidateRange(1,21)][int]$Through,
    [ValidateSet(2,3)][int]$Party=2,
    [ValidateSet('Run','Chest','Host','Client','Restart','Observer')][string]$Scenario='Run',
    [ValidateRange(1024,65490)][int]$Port=28891,
    [string]$Engine="$env:USERPROFILE\Epic Games\UE_5.9\Engine",
    [switch]$Full,
    [switch]$Evade,
    [switch]$DropLeader,
    [switch]$CycleLeader,
    [ValidateSet('Terminal','Boss','FinalHit','Extraction')][string]$CutAt='Terminal',
    [switch]$Quality,
    [ValidateSet(-1,0,60,120,200)][int]$Rtt=-1,
    [ValidateSet(-1,0,1,5)][int]$Loss=-1,
    [ValidateRange(-1,50)][int]$Jitter=-1,
    [ValidateRange(0,11)][int]$ProfileOffset=0,
    [ValidateRange(900,27000)][int]$OutageMs=900,
    [ValidateRange(1550,27000)][int]$SuspendMs=1550,
    [switch]$Steady,
    [switch]$Render,
    [ValidateRange(-1,2)][int]$GearTier=-1,
    [switch]$InterruptAuthority,
    [ValidateSet('Transit','Kit','Commit','Receipt')][string]$RestartAt='Transit',
    [hashtable]$Directory
)
$ErrorActionPreference='Stop'
$Root=Split-Path -Parent $PSScriptRoot
$Editor=Join-Path $Engine 'Binaries\Win64\UnrealEditor-Cmd.exe'
$Project=Join-Path $Root 'Frontier.uproject'
if (!$Through) { $Through=$Map }
if (($DropLeader -or $CutAt -ne 'Terminal') -and $Scenario -ne 'Client') { throw 'Choose Client to interrupt a pilot.' }
if ($Quality -and $Scenario -ne 'Run') { throw 'Use -Quality only for the Run scenario.' }
if (($Steady -or !$Quality) -and ($OutageMs -ne 900 -or $SuspendMs -ne 1550)) { throw 'Interruptions require -Quality without -Steady.' }
if (!$Quality -and ($Rtt -ne -1 -or $Loss -ne -1 -or $Jitter -ne -1 -or $ProfileOffset -or $Steady)) { throw 'Network settings require -Quality.' }
if ($Through -eq 16 -or $Map -eq 16) { throw 'Map 16 is a retired fixture.' }
$MapIds=@($Map..$Through | Where-Object { $_ -ne 16 })
if ($CycleLeader -and ($Scenario -ne 'Run' -or $Directory -or $Quality -or $Full)) {throw 'Use CycleLeader on the loopback route alone.'}
if ($Through -lt $Map -or ($Through -ne $Map -and $Scenario -ne 'Run')) { throw 'Invalid map sequence.' }
$Run=Join-Path $Root ('Saved\C11_'+[guid]::NewGuid().ToString('N').Substring(0,8))
$Mailbox=Join-Path $Run 'FrontierDeferred'
[void][IO.Directory]::CreateDirectory($Run)
[void][IO.Directory]::CreateDirectory($Mailbox)
$All=[Collections.Generic.List[object]]::new()
$Roles=@(0,2,3,4)
if ($RestartAt -ne 'Transit' -and (!$Directory -or $Scenario -ne 'Restart' -or ($RestartAt -eq 'Kit' -and $GearTier -lt 0))) {
    throw 'Crash cut requires directory Restart. Kit also requires equipped profiles.'
}
if ($Scenario -eq 'Observer' -and (!$Directory.OnObserver -or $Full)) { throw 'Observer requires C13 short mission' }
if ($null -ne $Directory) {
    if ($PSVersionTable.PSVersion -lt [version]'7.4' -or $Through -ne $Map -or $Directory.Claim -cnotmatch '^[0-9a-f]{32}$' -or
        $Directory.ApiPort -lt 1024 -or $Directory.ApiPort -gt 65535 -or $Directory.Lobby -le 0 -or
        $Directory.Mission -cnotmatch '^[0-9a-f]{32}$' -or $Directory.Key -notmatch '^[0-9a-f]{64}$' -or
        $Directory.Tickets.Count -ne $Party -or $Directory.Roles.Count -ne $Party -or
        @($Directory.Tickets | Sort-Object -Unique).Count -ne $Party) { throw 'Invalid C13 fixture' }
    for ($i=0;$i -lt $Party;$i++) {
        if ($Directory.Tickets[$i] -cnotmatch '^[0-9a-f]{32}$' -or $Directory.Roles[$i] -notin (0..5)) {
            throw 'Invalid C13 participant'
        }
        $Roles[$i+1]=[int]$Directory.Roles[$i]
    }
}
$Common=@('-game','-FrontierNetProbe','-FrontierMatchProbe','-FrontierC11','-unattended','-nosplash','-NoSound','-NoVSync',
    '-NoP4','-NoLoadingScreen','-NoCrashDialog','-NoCrashReportClient','-NoOnlineSubsystem','-NoEOS','-NoAnalytics',
    '-NoEpicPortal','-NoSendAnalytics','-NoScreenMessages','-NoLogTimes','-forcelogflush','-Multiprocess','-NoAutoSDK','-NoTurnkey',
    '-NoUBA','-NoXGE','-NoDependsGathering','-NoMessaging','-NoZen','-NoSharedDDC','-NoRemoteShaderCompile','-FrontierMobileQA','-corelimit=2','-DDC=(EnginePak=InstalledEnginePak,Local)',
    '-DisablePlugins=RuntimeTelemetry,StudioTelemetry,EditorTelemetry,HttpInsights,OnlineSubsystemEOS,EOSShared,EOSVoiceChat,ModelContextProtocol,AIAssistant,LauncherChunkInstaller,Sentry',
    '-ini:Engine:[HTTP]:bEnableHttp=False,[HTTP]:bUseNullHttp=True,[Zen]:AutoLaunch=False,[CrashReportClient]:bSendLogFile=False,[CrashReportClient]:bAgreeToCrashUpload=False,[CrashReportClient]:bSendUnattendedBugReports=False,[DevOptions.Shaders]:bAllowAsynchronousShaderCompiling=False,[/Script/Engine.Engine]:MediumFontName=/Engine/EngineFonts/Roboto.Roboto,[/Script/Engine.Engine]:SmallFontName=/Engine/EngineFonts/Roboto.Roboto','-ExecCmds="t.MaxFPS 40"')
if ($CycleLeader) { $Common+='-FrontierCycleLeader' }
if ($GearTier -ge 0) { $Common+=@('-FrontierGear',"-FrontierGearTier=$GearTier") }
if ($Full) { $Common+='-FrontierFullEncounter' }
if ($Evade) {
    if (!$Full -or $Scenario -ne 'Run') { throw 'Evasive pilots require a full Run.' }
    $Common+='-FrontierEvade'
}
if ($Quality) {
    $Common+=@('-FrontierC12',"-C12Outage=$OutageMs","-C12Suspend=$SuspendMs")
    if ($Rtt -ne -1) { $Common+="-C12Rtt=$Rtt" }
    if ($Loss -ne -1) { $Common+="-C12Loss=$Loss" }
    if ($Jitter -ne -1) { $Common+="-C12Jitter=$Jitter" }
    if ($ProfileOffset) { $Common+="-C12Offset=$ProfileOffset" }
    if ($Steady) { $Common+='-C12Steady' }
}
if ($InterruptAuthority -and (!$Directory -or $Scenario -ne 'Run' -or $Quality -or $Through -ne $Map)) {
    throw 'InterruptAuthority requires a single C13 Run.'
}
$Case="$Scenario M$Map-$Through x$Party Full=$Full C12=$Quality Evade=$Evade"
$Time=[Diagnostics.Stopwatch]::StartNew()
$Budget=510+$MapIds.Count*$(if ($Full) { 460 } else { 120 })
$ErrorPattern='(?im)Fatal error:|Ensure condition failed|Assertion failed|TravelFailure|FRONTIER_(?:CREATURE|RIG) missing|FRONTIER_\w+ FAIL(?:ED)?\b.*|Failed to compile Material|Failed to find shader'

function Start-FrontierMission([int]$N,[bool]$Resume=$false) {
    $Profile=Join-Path $Run "C9Pilot$N"
    $TempRoot=Join-Path $Profile 'Temp'
    [void][IO.Directory]::CreateDirectory($TempRoot)
    $Log=Join-Path $Run "$N-$Resume.log"
    $Level=if ($Map -eq 1) { 'MapOne' } else { 'RedArsenal' }
    $Side=if ($N) { 'Join' } else { 'Server' }
    $URL="/Game/Maps/$($Level)?Mission=${Map}?Link=${Side}?Party=${Party}?Port=${Port}?Pilot=$($Roles[$N])?Campaign=1?Through=$Through"
    if ($Resume -and !$N) { $URL+='?Restore=1' }
    $Options=@(('"'+$Project+'"'),$URL)+$Common+@(('-UserDir="'+$Profile+'"'),('-abslog="'+$Log+'"'),('-FrontierMailbox="'+$Mailbox+'"'))
    # Restart must still fit the real 30 second grace window. Permit the
    # replacement editor to finish its uncooked asset scan on four cores.
    if ($Resume) { $Options=$Options -replace '^-corelimit=2$','-corelimit=4' }
    if ($Render -and $N -eq 1) { $Options+=@('-dx11','-windowed','-RenderOffscreen','-ResX=1280','-ResY=720','-FrontierLinkTouch') }
    else { $Options+='-nullrhi' }
    if (!$Resume) {
        switch ($Scenario) {
            'Host' { $Options+='-C11LeaveHost' }
            'Observer' { $Options+='-FrontierC13Observer' }
            'Client' {
                $Options+='-C11LoseClient'
                $Options+="-C11Cut=$CutAt"
                if ($DropLeader) { $Options+='-C11DropLeader' }
            }
            'Restart' {
                if (!$N) { $Options+=if ($RestartAt -eq 'Transit') { '-C11LoseServer' } else { "-FrontierCrash$RestartAt" } }
            }
            'Chest' { if ($N -eq $Party) { $Options+='-C11BreakChest' } }
        }
    }
    $OldTemp=$env:TEMP; $OldTmp=$env:TMP
    $CacheVar='UE-LocalDataCachePath'
    $PrevCache=[Environment]::GetEnvironmentVariable($CacheVar,'Process')
    try {
        $env:TEMP=$TempRoot; $env:TMP=$TempRoot
        # A writable local cache is mandatory. Otherwise UE attempts to bring up Zen services.
        $CacheDir=Join-Path $Root 'Saved\Cache'
        [void][IO.Directory]::CreateDirectory($CacheDir)
        [Environment]::SetEnvironmentVariable($CacheVar,$CacheDir,'Process')
        $Launch=@{}
        if ($null -ne $Directory) {
            $Options+='-FrontierDirectoryMission'
            # Give each child only the credentials for its own side of the session.
            $Env13=@{FRONTIER_C13_SERVER_KEY=$null;FRONTIER_C13_MISSION=$null;FRONTIER_C13_LOBBY=$null
                     FRONTIER_C13_PORT=$null;FRONTIER_C13_TICKET=$null;FRONTIER_C13_CLAIM=$null}
            if ($N) {
                $Env13.FRONTIER_C13_TICKET=$Directory.Tickets[$N-1]
            } else {
                $Env13.FRONTIER_C13_SERVER_KEY=$Directory.Key
                $Env13.FRONTIER_C13_CLAIM=$Directory.Claim
                $Env13.FRONTIER_C13_PORT=[string]$Directory.ApiPort
                $Env13.FRONTIER_C13_LOBBY=[string]$Directory.Lobby
                $Env13.FRONTIER_C13_MISSION=$Directory.Mission
            }
            $Launch.Environment=$Env13
        }
        $Child=Start-Process -FilePath $Editor -WorkingDirectory (Split-Path -Parent $Editor) -ArgumentList $Options -WindowStyle Hidden -PassThru @Launch
    }
    finally { $env:TEMP=$OldTemp; $env:TMP=$OldTmp; [Environment]::SetEnvironmentVariable($CacheVar,$PrevCache,'Process') }
    $Info=[pscustomobject]@{ Number=$N; File=$Log; Job=$Child; Done=$false; Resumed=$Resume }
    $All.Add($Info)
    Write-Host "C11 $($Time.Elapsed) START $($Child.Id) $URL $Log"
    return $Info
}
function Test-FrontierRecoverableServer([object]$Info) {
    return ($null -ne $Directory -and !$Info.Number -and !$Info.Resumed -and
        $Scenario -eq 'Run' -and !$Quality -and $Through -eq $Map -and
        (Test-Path -LiteralPath (Join-Path $Run "C9Pilot0\Saved\FrontierLink\Route_$Port.bin") -PathType Leaf))
}
function Read-FrontierMission([object]$Info) {
    if ($Time.Elapsed.TotalSeconds -ge $Budget) { throw "Timeout $Case at $Run" }
    if (![IO.File]::Exists($Info.File)) { return '' }
    $Stream=[IO.File]::Open($Info.File,[IO.FileMode]::Open,[IO.FileAccess]::Read,[IO.FileShare]::ReadWrite)
    try { $Reader=[IO.StreamReader]::new($Stream); try { $Body=$Reader.ReadToEnd() } finally { $Reader.Dispose() } }
    finally { $Stream.Dispose() }
    if ($Body -match $ErrorPattern) {
        $failure=$Matches[0]
        if ($failure -in 'Fatal error:', 'Assertion failed' -and (Test-FrontierRecoverableServer $Info)) {
            # Finish recovery before reporting a real UE crash as a QA failure.
            # Do not suppress failed gameplay assertions, ensures or shader errors.
            if (!$Info.Job.HasExited -or $Info.Job.ExitCode -ne 0) { return $Body }
        }
        if ($failure.TrimEnd() -eq 'FRONTIER_LINK FAILED Motion, correction, camera or authority check failed' -and
            $Body.Contains('FRONTIER_C11 CLAIM granted=0 already=0 failed=0') -and $Info.Number -gt 0) {
            # The UE combat probe also requires a victory. Preserve the failure
            # and distinguish a reported defeat from an input/camera regression.
            $serverLog=$All[0].File
            if ([IO.File]::Exists($serverLog)) {
                $serverText=Get-Content -LiteralPath $serverLog -Raw
                if ($serverText -and $serverText.Contains("FRONTIER_LINK RESULT winner=2 published=$Party")) {
                    throw "Victory required. Server reported party defeat and client received no reward. Check $serverLog and $($Info.File)."
                }
            }
        }
        throw "Engine error $failure in $($Info.File)"
    }
    return $Body
}

try {
    $Authority=Start-FrontierMission 0
    while ((Read-FrontierMission $Authority) -notmatch 'FRONTIER_LINK READY') {
        if ($Authority.Job.HasExited) { throw "Server not started $($Authority.File)" }
        Start-Sleep -Milliseconds 125
    }
    for($I=1;$I -le $Party;$I++) { [void](Start-FrontierMission $I) }
    $Checks=@()
    $Broken=0
    $Requeued=$false
    $LostStock=0
    $Recovered=$false
    $CrashDiagnostic=$null
    $SavedReceipts=0
    $InjectedLoss=$false
    while (@($All | Where-Object { !$_.Done }).Count) {
        foreach ($Info in $All.ToArray()) {
            if ($Info.Done) { continue }
            $Body=Read-FrontierMission $Info
            # Fault injection only. No marker or special launch flag in UE.
            # The normal unexpected-exit path below must take over unaided.
            if ($InterruptAuthority -and !$InjectedLoss -and !$Info.Number -and !$Info.Resumed -and
                $Body.Contains('FRONTIER_C11 PHASE id=2 stage=2 terminals=1') -and
                !$Body.Contains('FRONTIER_C11 PHASE id=2 stage=3') -and (Test-FrontierRecoverableServer $Info)) {
                if ($Info.Job.HasExited) { throw 'Authority already gone' }
                Stop-Process -InputObject $Info.Job -Force -ErrorAction Stop
                if (!$Info.Job.WaitForExit(5000)) { throw 'Interrupt timed out' }
                $InjectedLoss=$true
                Write-Host "C13 interruption stage=2 pid=$($Info.Job.Id)"
            }
            if ($Scenario -eq 'Observer' -and !$Info.Number -and !$Requeued -and
                $Body.Contains("FRONTIER_C13 DEPART seat=$($Party-1) lives=0 penalty=0")) {
                & $Directory.OnObserver
                $Requeued=$true
            }
            $cut=!$Info.Number -and !$Info.Resumed -and $Scenario -eq 'Restart' -and $RestartAt -ne 'Transit' -and
                $Body.Contains("FRONTIER_C13 CUT $($RestartAt.ToLowerInvariant())")
            if ($cut) {
                if ($RestartAt -eq 'Kit') {
                    if ($Body -notmatch 'CUT kit spent=(\d+) stage=(\d+)' -or !$Matches[1]) { throw 'No saved debit' }
                    $LostStock=[int]$Matches[1]
                    if (!$LostStock) { throw 'No saved debit' }
                }
                # Only the isolated headless instance returned by this invocation.
                if ($Info.Job.HasExited) { throw 'Authority ended before forced termination' }
                Stop-Process -InputObject $Info.Job -Force -ErrorAction Stop
                if (!$Info.Job.WaitForExit(5000)) { throw 'Authority still running' }
                Write-Host "C13 CUT $RestartAt stock=$LostStock pid=$($Info.Job.Id)"
            }
            if (!$Info.Job.HasExited) { continue }
            $Info.Done=$true
            # The normal local launcher can also recover an actual process loss,
            # outside a scripted cut. Only reuse a completed checkpoint belonging
            # to this server profile. Reject a second failure or a clean shutdown.
            $unexpected=!$cut -and $Info.Job.ExitCode -ne 0 -and (Test-FrontierRecoverableServer $Info)
            if ($unexpected) {
                Write-Host "C13 UNEXPECTED server exit $($Info.Job.ExitCode). Attempting one restore."
                if ($Body -match $ErrorPattern) {
                    $CrashDiagnostic="Engine error $($Matches[0]) in $($Info.File)"
                    Write-Warning $CrashDiagnostic
                }
                $Recovered=$true
                [void](Start-FrontierMission 0 $true)
                continue
            }
            if (!$cut -and $Info.Job.ExitCode -ne 0) { throw "Exit $($Info.Job.ExitCode) in $($Info.File)" }
            if ($null -ne $Directory) {
                foreach ($PrivateValue in @($Directory.Key,$Directory.Claim)+$Directory.Tickets) {
                    if ($Body.Contains($PrivateValue)) { throw 'C13 credential in test log' }
                }
                if (!$Info.Number) {
                    $Paid=$Party-[int]($Scenario -eq 'Host')
                    if (!$Body.Contains("FRONTIER_C13 HANDOFF map=$Map seats=$Party replayBlocked=1")) { throw 'Missing C13 handoff' }
                    if ($Info.Resumed) {
                        if (!$Body.Contains("FRONTIER_C13 RESTORE seats=$Party") -or $Body.Contains('FRONTIER_C13 ADMIT ')) {
                            throw 'Replacement failed to bind the original C13 roster'
                        }
                    } else {
                        if ([regex]::Matches($Body,'FRONTIER_C13 ADMIT ').Count -ne $Party) { throw 'Incomplete C13 audit' }
                        for ($j=0; $j -lt $Party; $j++) {
                            if (!$Body.Contains("FRONTIER_C13 ADMIT seat=$j role=$($Directory.Roles[$j])")) {
                                throw 'C13 class or account ordering differs'
                            }
                        }
                    }
                    if ($Info.Resumed -and $Body -match 'FRONTIER_C13 RECEIPTS saved=(\d+)') {
                        $SavedReceipts=[int]$Matches[1]
                        if ($SavedReceipts -ge (1 -shl $Party)) { throw 'Invalid receipt mask' }
                    }
                    if ($Info.Resumed -and $RestartAt -eq 'Receipt' -and
                        (!$SavedReceipts -or !$Body.Contains("RESTORE seats=$Party settled=1 pending=-1") -or
                        $Body -notmatch 'FRONTIER_C11 REJOIN seat=\d+ receipt=1')) { throw 'Missing receipt recovery' }
                    if ($Info.Resumed -and $RestartAt -eq 'Kit') {
                        $stock=0
                        foreach ($equip in [regex]::Matches($Body,'FRONTIER_GEAR EQUIP .*?restored=(\d+)')) { $stock+=[int]$equip.Groups[1].Value }
                        if (!$LostStock -or $stock -ne $LostStock) { throw 'Wrong equipment balance after process failure' }
                        Write-Host "C13 RESTORED debit=$stock"
                    }
                    if ($Info.Resumed -and $RestartAt -eq 'Commit' -and !$Body.Contains("RESTORE seats=$Party settled=1 pending=0")) {
                        throw 'Did not replay committed outcome'
                    }
                    if (!$cut -and !$Body.Contains('FRONTIER_C11 BREAK server=1') -and
                        !$Body.Contains("FRONTIER_C13 SETTLED seats=$Party rewards=$Paid duplicate=1")) { throw 'Missing C13 receipt' }
                }
            }
            if ($cut -or $Body -match 'FRONTIER_C11 BREAK (\w+)=1') {
                $Broken++
                if (!$cut) { Write-Host "C11 $($Time.Elapsed) BREAK $($Matches[1])" }
                if ($Info.Resumed -or $Broken -gt 1) { throw 'Repeated break' }
                if (!$Info.Number -and $Directory.OnRestart) { & $Directory.OnRestart }
                [void](Start-FrontierMission $Info.Number $true)
                continue
            }
            if ($Scenario -eq 'Host' -and $Body -match 'FRONTIER_C11 HOST LEFT penalty=180') { $Broken++; continue }
            if ($Scenario -eq 'Observer' -and $Info.Number -eq $Party) {
                if (!$Requeued -or !$Body.Contains('FRONTIER_LINK GRANTED once') -or
                    $Body -notmatch 'FRONTIER_C13 OBSERVER seat=(\d+) switches=(\d+) granted=1 penalty=0' -or
                    [int]$Matches[1] -ne $Party-1 -or ($Party -eq 3 -and [int]$Matches[2] -lt 1)) {
                    throw 'Observer failed to leave, switch camera or receive the deferred chest'
                }
                $Broken++
                continue
            }
            $Proofs=[regex]::Matches($Body,'FRONTIER_C11 PASS map=(\d+) party=(\d+) seat=(-?\d+) ready=(\d+) terminals=7 boss=1 split=(\d+) deaths=(\d+) resumed=(\d+) restored=(\d+) exits=(\d+) digest=([A-F0-9]+)')
        $Awards=[regex]::Matches($Body,'FRONTIER_A3 PASS map=(\d+) leader=([123]) mvp=([123])')
        $Catalogs=[regex]::Matches($Body,'FRONTIER_CATALOG map=(\d+) code=([A-F0-9]+) props=(\d+)')
        if ($Catalogs.Count -ne $MapIds.Count) { throw 'Mission catalogs missing or repeated' }
        if ($CycleLeader -and !$Info.Number -and
            (([regex]::Matches($Body,'FRONTIER_C11 REJOIN seat=0 ')).Count -ne $MapIds.Count -or
             ([regex]::Matches($Body,'FRONTIER_A1 LEADER previous=1 current=[23] ')).Count -lt $MapIds.Count)) {
             throw 'Missing reconnect or leader handover'
        }
        if ($Awards.Count -ne $MapIds.Count) { throw "Missing mission authority or MVP in $($Info.File)" }
        if ($Proofs.Count -ne $MapIds.Count) { throw "Unexpected mission count $($Proofs.Count) in $($Info.File)" }
            if (!$Info.Number) {
                if ($GearTier -ge 0) {
                    $audits=[regex]::Matches($Body,"FRONTIER_GEAR PASS seats=$Party spent=(\d+) left=(\d+) replay=(\d+)")
                    if ($audits.Count -ne $MapIds.Count) { throw 'Missing equipment audit' }
                    foreach ($audit in $audits) {
                        if ([int]$audit.Groups[1].Value+[int]$audit.Groups[2].Value -ne 5*$Party -or
                            $audit.Groups[3].Value -ne $audit.Groups[1].Value) { throw 'Medical inventory mismatch' }
                        Write-Host $audit.Value
                    }
                }
                if ($Scenario -eq 'Restart' -and $Body -notmatch 'FRONTIER_C11 RESTORED') { throw 'Missing server restore' }
                if ($Scenario -in 'Restart','Chest','Client' -and $Body -notmatch 'FRONTIER_C11 REJOIN') { throw 'No authenticated return' }
                if ($DropLeader -and ($Body -notmatch 'FRONTIER_C11 REJOIN seat=0' -or
                $Body -notmatch 'FRONTIER_A1 LEADER previous=1 current=[23]')) { throw 'Missing leader succession and return' }
            if ($Scenario -eq 'Host' -and $Body -notmatch 'FRONTIER_C11 EXIT seat=0') { throw 'No host departure' }
            }
            elseif ($Info.Resumed -and $Scenario -eq 'Chest' -and $Body -notmatch 'CLAIM granted=0 already=1 failed=0') { throw 'Invalid post-chest replay' }
            foreach ($Proof in $Proofs) {
                $G=$Proof.Groups
                if ([int]$G[2].Value -ne $Party -or [int]$G[4].Value -ne (1 -shl $Party)-1) { throw 'Incomplete roster' }
                if (!$Info.Number -and ($Scenario -eq 'Restart' -or $Recovered) -and
                    (([int]$G[7].Value -bor $SavedReceipts) -ne (1 -shl $Party)-1 -or [int]$G[8].Value -ne 1)) { throw 'Incomplete party after restart' }
                $number=[int]$G[1].Value
            $stamp=@($Catalogs | Where-Object { [int]$_.Groups[1].Value -eq $number })
            $result=@($Awards | Where-Object { [int]$_.Groups[1].Value -eq $number })
            if ($stamp.Count -ne 1 -or $result.Count -ne 1) {throw "Missing exact map $number"}
            if ($CycleLeader -and ([int]$G[7].Value -band 1) -ne 1) { throw "Seat zero did not return on $number" }
            if ($CycleLeader -and [int]$G[3].Value -eq 0) {
                $cutIndex=($number-1-[int]($number -gt 16))%4
                if (([regex]::Matches($Body,"FRONTIER_A3 CUT map=$number point=$cutIndex ")).Count -ne 1 -or
                    ([regex]::Matches($Body,"FRONTIER_A3 REOPEN map=$number ")).Count -ne 1) { throw "Missed cut on $number" }
            }
            $Checks+=[pscustomobject]@{ Map=$number; Catalog=$stamp[0].Groups[2].Value; Leader=$result[0].Groups[2].Value; MVP=$result[0].Groups[3].Value; Seat=[int]$G[3].Value; Digest=$G[10].Value; Split=$G[5].Value; Respawns=$G[6].Value; Resumed=$G[7].Value }
            }
        }
        Start-Sleep -Milliseconds 120
    }
    if ($InterruptAuthority -and (!$InjectedLoss -or !$Recovered)) { throw 'Unplanned loss not exercised' }
    if (($Scenario -eq 'Run') -ne ($Broken -eq 0)) { throw "Unexpected interruption count $Broken" }
    foreach($M in $MapIds) {
        $Slice=@($Checks | Where-Object { $_.Map -eq $M })
        $Count=1+$Party-[int]($Scenario -in 'Host','Observer')
        if (@($Slice.Catalog | Sort-Object -Unique).Count -ne 1 -or
            @($Slice.Leader | Sort-Object -Unique).Count -ne 1 -or @($Slice.MVP | Sort-Object -Unique).Count -ne 1) {
            throw "Inconsistent world, leader or MVP on $M"
        }
        if ($Slice.Count -ne $Count -or @($Slice.Seat | Sort-Object -Unique).Count -ne $Count -or @($Slice.Digest | Sort-Object -Unique).Count -ne 1) { throw "Different authority and client states on $M" }
    }
    $Checks | Export-Csv -LiteralPath (Join-Path $Run 'proofs.csv')
    if ($CrashDiagnostic) { throw "Mission restored after UE failure. $CrashDiagnostic" }
    if ($Quality) {
        & (Join-Path $PSScriptRoot 'TestC12Results.ps1') -Suites (Split-Path -Leaf $Run)
        if (!$Steady) {
            $Resumes=Import-Csv -LiteralPath (Join-Path $Run 'resume.csv')
            if (@($Resumes).Count -ne 2*$MapIds.Count) { throw 'Missing C12 interruptions.' }
            foreach ($Resume in $Resumes) {
                $Required=if ($Resume.event -eq 1) { $OutageMs } else { $SuspendMs }
                if ([int]$Resume.outage_ms -lt $Required -or [int]$Resume.outage_ms -gt $Required+1000) { throw 'C12 interruption duration mismatch.' }
            }
        }
    }
    Write-Host "C11 PASS $Case proofs=$($Checks.Count) $($Time.Elapsed) $Run"
}
finally {
    foreach ($Info in $All) {
        if (!$Info.Job.HasExited) { Stop-Process -InputObject $Info.Job -Force -ErrorAction SilentlyContinue }
    }
}
