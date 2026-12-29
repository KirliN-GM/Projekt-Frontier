# Windows Development. One process per seat, real local links, isolated saves.
# .\Tools\CheckLink.ps1 -Maps 1,15 -Party 2,3,6,10 -Replay -Rounds 2
# .\Tools\CheckLink.ps1 -Maps 1 -Party 2 -Listen -Render
[CmdletBinding()]
param(
    [string]$Package,
    [string]$Output,
    [ValidateNotNullOrEmpty()][ValidateRange(1,21)][ValidateScript({$_ -ne 16})][int[]]$Maps=(1..15)+(17..21),
    [ValidateNotNullOrEmpty()][ValidateScript({$_ -in 2,3,6,10})][int[]]$Party=@(3),
    [switch]$Listen,
    [ValidateRange(1024,65499)][int]$Port=27930,
    [switch]$Render,
    [switch]$Travel,
    [switch]$Combat,
    [switch]$Replay,
    [ValidateRange(1,3)][int]$Rounds=1
)
$ErrorActionPreference='Stop'
if ($Listen -and !$PSBoundParameters.ContainsKey('Party')) { $Party=@(2) }
if ($Listen -and ($Party.Count -ne 1 -or $Party[0] -ne 2)) { throw '-Listen requires -Party 2.' }
if ($Listen -and $Replay) { throw '-Replay requires the dedicated server.' }
if ($Combat -and $Replay) { throw 'Combat keeps every pilot connected.' }
if ($Travel -and ($Replay -or $Maps.Count -lt 2 -or ($Maps -join ',') -ne (($Maps[0]..$Maps[-1]) -join ',') -or $Maps[-1] -lt $Maps[0])) {
    throw 'Travel requires ascending consecutive maps, without Replay. Use a separate Replay scenario to restart a client.'
}
if (@($Party | Sort-Object -Unique).Count -ne $Party.Count -or @($Maps | Sort-Object -Unique).Count -ne $Maps.Count) {
    throw 'Use -Rounds for repeats. Maps and party sizes must be unique.'
}
$root=Split-Path -Parent $PSScriptRoot
if (!$Package) { $Package=Join-Path $root 'Builds\Windows' }
if (!$Output) { $Output=Join-Path $root 'Saved\WindowsQA\Link' }
$Package=$ExecutionContext.SessionState.Path.GetUnresolvedProviderPathFromPSPath($Package)
$Output=$ExecutionContext.SessionState.Path.GetUnresolvedProviderPathFromPSPath($Output)
$exe=Join-Path $Package 'Frontier\Binaries\Win64\Frontier.exe'
if (!(Test-Path -LiteralPath $exe -PathType Leaf)) { throw "Missing $exe" }
if (!(Get-ChildItem -LiteralPath (Join-Path $Package 'Frontier\Content\Paks') -Filter '*.pak' -File)) {
    throw "Missing cooked content in $Package"
}
# The short run ID keeps the mailbox and save filenames below MAX_PATH. No
# previous run's configured user directory or logs are ever reused.
$group='F9'+[guid]::NewGuid().ToString('N').Substring(0,12)
$accounts=Join-Path (Split-Path -Parent $Output) $group
if ($accounts.Length -gt 152) {
    $accounts=Join-Path (Join-Path $root 'Saved') $group
}
$logs=Join-Path $Output $group
if ((Test-Path -LiteralPath $accounts) -or (Test-Path -LiteralPath $logs)) { throw 'QA directory collision' }
$mailbox=Join-Path $accounts 'Saved\C9\FrontierDeferred'
[void][IO.Directory]::CreateDirectory($mailbox)
[void][IO.Directory]::CreateDirectory($logs)
$index=Join-Path $logs 'Link.txt'
function Write-FrontierLinkStatus([string]$Line) {
    [IO.File]::AppendAllText($index,$Line+[Environment]::NewLine)
    Write-Host $Line
}
Write-FrontierLinkStatus "EXE=$exe"
Write-FrontierLinkStatus "LOGS=$logs"
Write-FrontierLinkStatus "PROFILES=$accounts"
Write-FrontierLinkStatus "MAILBOX=$mailbox"
Write-FrontierLinkStatus "PORT=$Port LISTEN=$Listen PARTY=$($Party -join ',') MAPS=$($Maps -join ',') ROUNDS=$Rounds REPLAY=$Replay RENDER=$Render"
$common=@('-FrontierNetProbe','-unattended','-nosplash','-NoSound','-NoVSync','-NoLoadingScreen',
    '-NoP4','-NoCrashDialog','-NoCrashReportClient','-NoOnlineSubsystem','-NoEOS','-NoAnalytics',
    '-NoEpicPortal','-NoSendAnalytics','-NoScreenMessages','-NoLogTimes','-forcelogflush',
    '-DisablePlugins=RuntimeTelemetry,StudioTelemetry,EditorTelemetry,HttpInsights,OnlineSubsystemEOS,EOSShared,EOSVoiceChat,ModelContextProtocol',
    '-ini:Engine:[HTTP]:bEnableHttp=False,[HTTP]:bUseNullHttp=True','-ExecCmds="t.MaxFPS 40"',
    ('-FrontierMailbox="'+$mailbox+'"'))
$errorPattern='(?im)^Log\w+: (?:Error|Fatal):.*|Fatal error:|Ensure condition failed|Assertion failed|TravelFailure|FRONTIER_(?:CREATURE|RIG) missing|FRONTIER_\w+ FAIL\b.*|Failed to compile Material|Failed to find shader'

function Read-FrontierLinkLog([string]$Path) {
    if (![IO.File]::Exists($Path)) { return '' }
    # File.ReadAllText would deny write sharing while UE is flushing READY.
    $stream=[IO.File]::Open($Path,[IO.FileMode]::Open,[IO.FileAccess]::Read,[IO.FileShare]::ReadWrite)
    try {
        $reader=[IO.StreamReader]::new($stream)
        try { return $reader.ReadToEnd() } finally { $reader.Dispose() }
    } finally { $stream.Dispose() }
}

function Start-FrontierLinkSeat([string]$Role,[int]$Seat) {
    $pilot=if ($Seat -eq 0) { 1 } else { $Seat % 6 }
    $userDir=Join-Path $accounts "C9Pilot$Seat"
    [void][IO.Directory]::CreateDirectory($userDir)
    $log=Join-Path $logs "$case-$Role$Seat.log"
    if (Test-Path -LiteralPath $log) { throw "Stale log at $log" }
    $url="/Game/Maps/$($level)?Mission=$($map)?Link=$($Role)?Party=$($size)?Port=$($Port)?Pilot=$pilot"
    if ($Travel) { $url+="?Through=$($Maps[-1])" }
    $flags=@($url)+$common+@(('-UserDir="'+$userDir+'"'),('-abslog="'+$log+'"'))
    if ($Combat) { $flags+='-FrontierMatchProbe' }
    if ($Render -and $Seat -eq 1) {
        $flags+=@('-dx11','-windowed','-RenderOffscreen','-ResX=1280','-ResY=720')
    } else { $flags+='-nullrhi' }
    $proc=Start-Process -FilePath $exe -WorkingDirectory (Split-Path -Parent $exe) -ArgumentList $flags -WindowStyle Hidden -PassThru
    $row=[pscustomobject]@{ Run=$proc; Seat=$Seat; Role=$Role; Path=$log; Checked=$false; Left=$false }
    [void]$jobs.Add($row)
    Write-FrontierLinkStatus "START $case PID=$($proc.Id) URL=$url PROFILE=$userDir LOG=$log"
    return $row
}

function Assert-FrontierLinkTime {
    if ($clock.ElapsedMilliseconds -ge (100000+12000*$Size+25000*$extra)) { throw "Timeout for $case. Check $index" }
}

function Wait-FrontierLinkReady($Leader) {
    while ($true) {
        Assert-FrontierLinkTime
        $body=Read-FrontierLinkLog $Leader.Path
        if ($Leader.Run.HasExited -or $body -match $errorPattern) {
            throw "Server failed before READY. Check $($Leader.Path)"
        }
        if ($body -cmatch 'FRONTIER_LINK READY\b') { return }
        Start-Sleep -Milliseconds 100
    }
}

function Wait-FrontierLinkGroup {
    do {
        Assert-FrontierLinkTime
        $running=$false
        foreach ($job in $jobs) {
            if ($job.Checked) { continue }
            if (!$job.Run.HasExited) { $running=$true; continue }
            $body=Read-FrontierLinkLog $job.Path
            $problem=[regex]::Match($body,$errorPattern)
            if ($job.Run.ExitCode -ne 0 -or $problem.Success) {
                throw "Exit $($job.Run.ExitCode) $($problem.Value) in $($job.Path)"
            }
            $expected=if ($Travel) { $Maps -join ',' } else { "$map" }
            $observed=([regex]::Matches($body,"FRONTIER_LINK PASS map=(\d+) party=$size\b")|ForEach-Object {$_.Groups[1].Value}) -join ','
            if ($observed -ne $expected -or [regex]::Matches($body,'FRONTIER_LINK PASS\b').Count -ne ($extra+1)) {
                throw "Missing, duplicate or wrong PASS. Check $($job.Path)"
            }
            $left=[regex]::Matches($body,'FRONTIER_LINK LEFT\b').Count
            if ($left -gt ($extra+1)) { throw "Duplicate LEFT. Check $($job.Path)" }
            if ($Travel -and $left -ne [regex]::Matches($body,'FRONTIER_LINK GRANTED once').Count) { throw "Unsettled exit. Check $($job.Path)" }
            $job.Left=$left
            if ($job.Role -eq 'Collect' -and [regex]::Matches($body,'FRONTIER_LINK GRANTED\b').Count -ne 1) {
                throw "Expected one deferred reward. Check $($job.Path)"
            }
            $job.Checked=$true
        }
        if ($running) { Start-Sleep -Milliseconds 100 }
    } while ($running)
}

function Invoke-FrontierLinkScenario([int]$Round,[int]$Map,[int]$Size) {
    $extra=if ($Travel) { $Maps.Count-1 } else { 0 }
    $case="P$Size-R$Round-M$Map"
    $level=if ($Map -eq 1) { 'MapOne' } else { 'RedArsenal' }
    $clock=[Diagnostics.Stopwatch]::StartNew()
    $jobs=[Collections.Generic.List[object]]::new()
    try {
        $leader=if ($Listen) { Start-FrontierLinkSeat 'Host' 1 } else { Start-FrontierLinkSeat 'Server' 0 }
        Wait-FrontierLinkReady $leader
        for ($seat=$leader.Seat+1;$seat -le $Size;++$seat) {
            Assert-FrontierLinkTime
            [void](Start-FrontierLinkSeat 'Join' $seat)
        }
        Wait-FrontierLinkGroup
        if ($Combat) {
            $body=Read-FrontierLinkLog $leader.Path
            if ([regex]::Matches($body,'FRONTIER_LINK MATCH hits=[1-9]\d* waves=[03] winner=0').Count -ne ($extra+1)) {
                throw "No confirmed combat outcome for $case. Check $index"
            }
        } elseif (!$Listen) {
            # Seat assignment is decided by connection order, not by PID or
            # process launch order. Restore only the profile that actually left.
            $leavers=@($jobs | Where-Object { $_.Role -eq 'Join' -and $_.Left })
            if (($leavers|Measure-Object -Property Left -Sum).Sum -ne ($extra+1)) { throw "Expected one exit per map for $case. Check $index" }
            Write-FrontierLinkStatus "LEFT $case count=$($extra+1)"
            if ($Replay) {
                Assert-FrontierLinkTime
                [void](Start-FrontierLinkSeat 'Collect' $leavers[0].Seat)
                Wait-FrontierLinkGroup
            }
        }
        Write-FrontierLinkStatus "PASS $case processes=$($jobs.Count) elapsedMs=$($clock.ElapsedMilliseconds)"
    } catch {
        Write-FrontierLinkStatus "FAIL $case $($_.Exception.Message)"
        throw
    } finally {
        # Only process objects created by this scenario. Never match by name.
        foreach ($job in $jobs) {
            try { if (!$job.Run.HasExited) { $job.Run.Kill() } }
            catch { Write-Warning "PID $($job.Run.Id) cleanup: $($_.Exception.Message)" }
            finally { $job.Run.Dispose() }
        }
    }
}

foreach ($count in $Party) {
    for ($iteration=1;$iteration -le $Rounds;++$iteration) {
        foreach ($mission in $Maps) {
            Invoke-FrontierLinkScenario $iteration $mission $count
            if ($Travel) { break }
        }
    }
}
Write-FrontierLinkStatus "COMPLETE scenarios=$($Maps.Count*$Party.Count*$Rounds) index=$index"
