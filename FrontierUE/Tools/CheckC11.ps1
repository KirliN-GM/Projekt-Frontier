# Local UE process harness. Profiles, mailboxes and transient caches are unique
# per suite. No package, installed client, phone, Epic login or public socket.
[CmdletBinding()]
param(
    [ValidateRange(1,21)][int]$Map=1,
    [ValidateRange(1,21)][int]$Through,
    [ValidateSet(2,3)][int]$Party=2,
    [ValidateSet('Run','Chest','Host','Client','Restart')][string]$Scenario='Run',
    [ValidateRange(1024,65490)][int]$Port=28891,
    [string]$Engine="$env:USERPROFILE\Epic Games\UE_5.9\Engine",
    [switch]$Full,
    [switch]$Quality,
    [ValidateSet(-1,0,60,120,200)][int]$Rtt=-1,
    [ValidateSet(-1,0,1,5)][int]$Loss=-1,
    [ValidateRange(-1,50)][int]$Jitter=-1,
    [ValidateRange(0,11)][int]$ProfileOffset=0,
    [ValidateRange(900,27000)][int]$OutageMs=900,
    [ValidateRange(1550,27000)][int]$SuspendMs=1550,
    [switch]$Steady,
    [switch]$Render
)
$ErrorActionPreference='Stop'
$Root=Split-Path -Parent $PSScriptRoot
$Editor=Join-Path $Engine 'Binaries\Win64\UnrealEditor-Cmd.exe'
$Project=Join-Path $Root 'Frontier.uproject'
if (!$Through) { $Through=$Map }
if ($Quality -and $Scenario -ne 'Run') { throw 'Use -Quality only for the Run scenario.' }
if (($Steady -or !$Quality) -and ($OutageMs -ne 900 -or $SuspendMs -ne 1550)) { throw 'Interruptions require -Quality without -Steady.' }
if (!$Quality -and ($Rtt -ne -1 -or $Loss -ne -1 -or $Jitter -ne -1 -or $ProfileOffset -or $Steady)) { throw 'Network settings require -Quality.' }
if ($Through -eq 16 -or $Map -eq 16) { throw 'Map 16 is a retired fixture.' }
$MapIds=@($Map..$Through | Where-Object { $_ -ne 16 })
if ($Through -lt $Map -or ($Through -ne $Map -and $Scenario -ne 'Run')) { throw 'Invalid map sequence.' }
$Run=Join-Path $Root ('Saved\C11_'+[guid]::NewGuid().ToString('N').Substring(0,8))
$Mailbox=Join-Path $Run 'FrontierDeferred'
[void][IO.Directory]::CreateDirectory($Run)
[void][IO.Directory]::CreateDirectory($Mailbox)
$All=[Collections.Generic.List[object]]::new()
$Roles=@(0,2,3,4)
$Common=@('-game','-FrontierNetProbe','-FrontierMatchProbe','-FrontierC11','-unattended','-nosplash','-NoSound','-NoVSync',
    '-NoP4','-NoLoadingScreen','-NoCrashDialog','-NoCrashReportClient','-NoOnlineSubsystem','-NoEOS','-NoAnalytics',
    '-NoEpicPortal','-NoSendAnalytics','-NoScreenMessages','-NoLogTimes','-forcelogflush','-Multiprocess','-NoAutoSDK','-NoTurnkey',
    '-NoUBA','-NoXGE','-NoDependsGathering','-NoMessaging','-NoZen','-NoSharedDDC','-NoRemoteShaderCompile','-FrontierMobileQA','-corelimit=2','-DDC=(EnginePak=InstalledEnginePak,Local)',
    '-DisablePlugins=RuntimeTelemetry,StudioTelemetry,EditorTelemetry,HttpInsights,OnlineSubsystemEOS,EOSShared,EOSVoiceChat,ModelContextProtocol,AIAssistant,LauncherChunkInstaller,Sentry',
    '-ini:Engine:[HTTP]:bEnableHttp=False,[HTTP]:bUseNullHttp=True,[Zen]:AutoLaunch=False,[CrashReportClient]:bSendLogFile=False,[CrashReportClient]:bAgreeToCrashUpload=False,[CrashReportClient]:bSendUnattendedBugReports=False,[DevOptions.Shaders]:bAllowAsynchronousShaderCompiling=False,[/Script/Engine.Engine]:MediumFontName=/Engine/EngineFonts/Roboto.Roboto,[/Script/Engine.Engine]:SmallFontName=/Engine/EngineFonts/Roboto.Roboto','-ExecCmds="t.MaxFPS 40"')
if ($Full) { $Common+='-FrontierFullEncounter' }
if ($Quality) {
    $Common+=@('-FrontierC12',"-C12Outage=$OutageMs","-C12Suspend=$SuspendMs")
    if ($Rtt -ne -1) { $Common+="-C12Rtt=$Rtt" }
    if ($Loss -ne -1) { $Common+="-C12Loss=$Loss" }
    if ($Jitter -ne -1) { $Common+="-C12Jitter=$Jitter" }
    if ($ProfileOffset) { $Common+="-C12Offset=$ProfileOffset" }
    if ($Steady) { $Common+='-C12Steady' }
}
$Case="$Scenario M$Map-$Through x$Party Full=$Full C12=$Quality"
$Time=[Diagnostics.Stopwatch]::StartNew()
$Budget=135+$MapIds.Count*$(if ($Full) { 460 } else { 120 })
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
            'Client' { $Options+='-C11LoseClient' }
            'Restart' { $Options+='-C11LoseServer' }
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
        $Child=Start-Process -FilePath $Editor -WorkingDirectory (Split-Path -Parent $Editor) -ArgumentList $Options -WindowStyle Hidden -PassThru
    }
    finally { $env:TEMP=$OldTemp; $env:TMP=$OldTmp; [Environment]::SetEnvironmentVariable($CacheVar,$PrevCache,'Process') }
    $Info=[pscustomobject]@{ Number=$N; File=$Log; Job=$Child; Done=$false; Resumed=$Resume }
    $All.Add($Info)
    Write-Host "C11 $($Time.Elapsed) START $($Child.Id) $URL $Log"
    return $Info
}
function Read-FrontierMission([object]$Info) {
    if ($Time.Elapsed.TotalSeconds -ge $Budget) { throw "Timeout $Case at $Run" }
    if (![IO.File]::Exists($Info.File)) { return '' }
    $Stream=[IO.File]::Open($Info.File,[IO.FileMode]::Open,[IO.FileAccess]::Read,[IO.FileShare]::ReadWrite)
    try { $Reader=[IO.StreamReader]::new($Stream); try { $Body=$Reader.ReadToEnd() } finally { $Reader.Dispose() } }
    finally { $Stream.Dispose() }
    if ($Body -match $ErrorPattern) { throw "Engine error $($Matches[0]) in $($Info.File)" }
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
    while (@($All | Where-Object { !$_.Done }).Count) {
        foreach ($Info in $All.ToArray()) {
            if ($Info.Done) { continue }
            $Body=Read-FrontierMission $Info
            if (!$Info.Job.HasExited) { continue }
            $Info.Done=$true
            if ($Info.Job.ExitCode -ne 0) { throw "Exit $($Info.Job.ExitCode) in $($Info.File)" }
            if ($Body -match 'FRONTIER_C11 BREAK (\w+)=1') {
                $Broken++
                Write-Host "C11 $($Time.Elapsed) BREAK $($Matches[1])"
                if ($Info.Resumed -or $Broken -gt 1) { throw 'Repeated break' }
                [void](Start-FrontierMission $Info.Number $true)
                continue
            }
            if ($Scenario -eq 'Host' -and $Body -match 'FRONTIER_C11 HOST LEFT penalty=180') { $Broken++; continue }
            $Proofs=[regex]::Matches($Body,'FRONTIER_C11 PASS map=(\d+) party=(\d+) seat=(-?\d+) ready=(\d+) terminals=7 boss=1 split=(\d+) deaths=(\d+) resumed=(\d+) restored=(\d+) exits=(\d+) digest=([A-F0-9]+)')
            if ($Proofs.Count -ne $MapIds.Count) { throw "Unexpected mission count $($Proofs.Count) in $($Info.File)" }
            if (!$Info.Number) {
                if ($Scenario -eq 'Restart' -and $Body -notmatch 'FRONTIER_C11 RESTORED') { throw 'Missing server restore' }
                if ($Scenario -in 'Restart','Chest','Client' -and $Body -notmatch 'FRONTIER_C11 REJOIN') { throw 'No authenticated return' }
                if ($Scenario -eq 'Host' -and $Body -notmatch 'FRONTIER_C11 EXIT seat=0') { throw 'No host departure' }
            }
            elseif ($Info.Resumed -and $Scenario -eq 'Chest' -and $Body -notmatch 'CLAIM granted=0 already=1 failed=0') { throw 'Invalid post-chest replay' }
            foreach ($Proof in $Proofs) {
                $G=$Proof.Groups
                if ([int]$G[2].Value -ne $Party -or [int]$G[4].Value -ne (1 -shl $Party)-1) { throw 'Incomplete roster' }
                $Checks+=[pscustomobject]@{ Map=[int]$G[1].Value; Seat=[int]$G[3].Value; Digest=$G[10].Value; Split=$G[5].Value; Respawns=$G[6].Value; Resumed=$G[7].Value }
            }
        }
        Start-Sleep -Milliseconds 120
    }
    if (($Scenario -eq 'Run') -ne ($Broken -eq 0)) { throw "Unexpected interruption count $Broken" }
    foreach($M in $MapIds) {
        $Slice=@($Checks | Where-Object { $_.Map -eq $M })
        $Count=1+$Party-[int]($Scenario -eq 'Host')
        if ($Slice.Count -ne $Count -or @($Slice.Seat | Sort-Object -Unique).Count -ne $Count -or @($Slice.Digest | Sort-Object -Unique).Count -ne 1) { throw "Different authority and client states on $M" }
    }
    $Checks | Export-Csv -LiteralPath (Join-Path $Run 'proofs.csv')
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
