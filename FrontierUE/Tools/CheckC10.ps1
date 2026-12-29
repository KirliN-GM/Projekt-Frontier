# Windows Development only. One dedicated server, one Windows process per client.
# .\Tools\CheckC10.ps1 -Maps 1 -Through 21 -Party 2,3
# .\Tools\CheckC10.ps1 -Maps 1,15 -Party 3 -ThirdPilot 5 -Render
# .\Tools\CheckC10.ps1 -Maps 4 -Party 6,10
# .\Tools\CheckC10.ps1 -Duel -Maps 1 -Through 21 -Render
# .\Tools\CheckC10.ps1 -Maps 1 -Party 3 -FullEncounter
[CmdletBinding()]
param(
    [string]$Package,
    [string]$Output,
    [ValidateNotNullOrEmpty()][ValidateRange(1,21)][ValidateScript({$_ -ne 16})][int[]]$Maps=@(1),
    [ValidateRange(1,21)][ValidateScript({$_ -ne 16})][int]$Through,
    [switch]$Travel,
    [switch]$Duel,
    [ValidateNotNullOrEmpty()][ValidateScript({$_ -in 2,3,6,10})][int[]]$Party=@(3),
    [ValidateScript({$_ -in 0,1,4,5})][int]$ThirdPilot=1,
    [ValidateRange(1024,65521)][int]$Port=28010,
    [switch]$Render,
    [switch]$FullEncounter,
    [ValidateRange(1,5)][int]$Rounds=1
)
$ErrorActionPreference='Stop'
if ($Duel) {
    if ($PSBoundParameters.ContainsKey('Party') -and ($Party.Count -ne 1 -or $Party[0] -ne 2)) {
        throw 'Duel requires exactly two players. Use -Duel without -Party.'
    }
    $Party=@(2)
}
if ($PSBoundParameters.ContainsKey('Through')) {
    if ($Maps.Count -ne 1 -or $Through -lt $Maps[0]) { throw 'Use -Maps <first> -Through <last> in ascending order.' }
    $Maps=@(($Maps[0]..$Through) | Where-Object { $_ -ne 16 })
    $Travel=$Maps.Count -gt 1
}
if ($Travel -and ($Maps.Count -lt 2 -or $Maps[0] -ge $Maps[-1] -or ($Maps -join ',') -ne ((($Maps[0]..$Maps[-1]) | Where-Object { $_ -ne 16 }) -join ','))) {
    throw 'Travel requires consecutive ascending maps.'
}
if (@($Party | Sort-Object -Unique).Count -ne $Party.Count -or @($Maps | Sort-Object -Unique).Count -ne $Maps.Count) {
    throw 'Use -Rounds for repeats. Maps and party sizes must be unique.'
}
$root=Split-Path -Parent $PSScriptRoot
if (!$Package) { $Package=Join-Path $root 'Builds\Windows' }
if (!$Output) { $Output=Join-Path $root 'Saved\WindowsQA\C10' }
$Package=$ExecutionContext.SessionState.Path.GetUnresolvedProviderPathFromPSPath($Package)
$Output=$ExecutionContext.SessionState.Path.GetUnresolvedProviderPathFromPSPath($Output)
$exe=Join-Path $Package 'Frontier\Binaries\Win64\Frontier.exe'
if (!(Test-Path -LiteralPath $exe -PathType Leaf)) { throw "Missing $exe" }
if (!(Get-ChildItem -LiteralPath (Join-Path $Package 'Frontier\Content\Paks') -Filter '*.pak' -File)) { throw "Missing cooked content in $Package" }
$group='F10'+[guid]::NewGuid().ToString('N').Substring(0,12)
$logs=Join-Path $Output $group
$profiles=if ($logs.Length -le 127) { $logs } else { Join-Path (Join-Path $root 'Saved') $group }
if ((Test-Path -LiteralPath $logs) -or (Test-Path -LiteralPath $profiles)) { throw 'QA directory collision' }
[void][IO.Directory]::CreateDirectory($logs)
$index=Join-Path $logs 'C10.txt'
function Write-FrontierC10Status([string]$Line) {
    [IO.File]::AppendAllText($index,$Line+[Environment]::NewLine)
    Write-Host $Line
}
Write-FrontierC10Status "EXE=$exe"
Write-FrontierC10Status "LOGS=$logs"
Write-FrontierC10Status "PROFILES=$profiles"
Write-FrontierC10Status "PORT=$Port PARTY=$($Party -join ',') MAPS=$($Maps -join ',') TRAVEL=$Travel DUEL=$Duel ROUNDS=$Rounds RENDER=$Render FULL=$FullEncounter"
$common=@('-FrontierNetProbe','-FrontierMatchProbe','-FrontierC10','-unattended','-nosplash','-NoSound','-NoVSync',
    '-NoP4','-NoLoadingScreen','-NoCrashDialog','-NoCrashReportClient','-NoOnlineSubsystem','-NoEOS','-NoAnalytics',
    '-NoEpicPortal','-NoSendAnalytics','-NoScreenMessages','-NoLogTimes','-forcelogflush',
    '-DisablePlugins=RuntimeTelemetry,StudioTelemetry,EditorTelemetry,HttpInsights,OnlineSubsystemEOS,EOSShared,EOSVoiceChat,ModelContextProtocol',
    '-ini:Engine:[HTTP]:bEnableHttp=False,[HTTP]:bUseNullHttp=True','-ExecCmds="t.MaxFPS 40"')
if ($FullEncounter) { $common+='-FrontierFullEncounter' }
$secondsPerMap=if ($FullEncounter) { 480 } else { 135 }
$errorPattern='(?im)^Log\w+: (?:Error|Fatal):.*|Fatal error:|Ensure condition failed|Assertion failed|TravelFailure|FRONTIER_(?:CREATURE|RIG) missing|FRONTIER_\w+ FAIL(?:ED)?\b.*|Failed to compile Material|Failed to find shader'

function Read-FrontierC10Log([string]$Path) {
    if (![IO.File]::Exists($Path)) { return '' }
    $stream=[IO.File]::Open($Path,[IO.FileMode]::Open,[IO.FileAccess]::Read,[IO.FileShare]::ReadWrite)
    try {
        $reader=[IO.StreamReader]::new($stream)
        try { return $reader.ReadToEnd() } finally { $reader.Dispose() }
    } finally { $stream.Dispose() }
}

function Start-FrontierC10Process([int]$Number,[int]$Pilot) {
    $side=if ($Number) { 'Join' } else { 'Server' }
    # LinkTestDir explicitly validates this C9Pilot prefix and a numeric suffix.
    $userDir=Join-Path $accounts "C9Pilot$Number"
    [void][IO.Directory]::CreateDirectory($userDir)
    $log=Join-Path $logs "$case-$side$Number.log"
    if (Test-Path -LiteralPath $log) { throw "Stale log at $log" }
    $level=if ($scenarioMaps[0] -eq 1) { 'MapOne' } else { 'RedArsenal' }
    $url="/Game/Maps/$($level)?Mission=$($scenarioMaps[0])?Link=$($side)?Party=$($Size)?Port=$($Port)?Pilot=$Pilot"
    if ($Duel) { $url+='?Duel=1' }
    if ($scenarioMaps.Count -gt 1) { $url+="?Through=$($scenarioMaps[-1])" }
    $flags=@($url)+$common+@(('-UserDir="'+$userDir+'"'),('-abslog="'+$log+'"'),('-FrontierMailbox="'+$mailbox+'"'))
    if ($Render -and $Number -eq 1) { $flags+=@('-dx11','-windowed','-RenderOffscreen','-ResX=1280','-ResY=720') }
    else { $flags+='-nullrhi' }
    $proc=Start-Process -FilePath $exe -WorkingDirectory (Split-Path -Parent $exe) -ArgumentList $flags -WindowStyle Hidden -PassThru
    $row=[pscustomobject]@{ Run=$proc; Side=$side; Pilot=$Pilot; UserDir=$userDir; Path=$log; Checked=$false }
    [void]$jobs.Add($row)
    Write-FrontierC10Status "START $case PID=$($proc.Id) URL=$url PROFILE=$userDir LOG=$log"
    return $row
}

function Assert-FrontierC10Time {
    if ($clock.Elapsed.TotalSeconds -ge (90+12*$Size+$secondsPerMap*$scenarioMaps.Count)) { throw "Timeout for $case. Check $index" }
}

function Wait-FrontierC10Ready($Leader) {
    while ($true) {
        Assert-FrontierC10Time
        $body=Read-FrontierC10Log $Leader.Path
        if ($Leader.Run.HasExited -or $body -match $errorPattern) { throw "Server failed before READY. Check $($Leader.Path)" }
        if ($body -cmatch "FRONTIER_LINK READY map=$($scenarioMaps[0]) party=$Size server=1\b") { return }
        Start-Sleep -Milliseconds 100
    }
}

# One ordered receipt per map per process. The socket join order determines
# the network seat, so verify all seat numbers exactly once instead of assuming
# a launch order. Compare final combat state independently of the link PASS.
function Assert-FrontierC10Transcript($Row,[string]$Body) {
    $server=$Row.Side -eq 'Server'
    $pve=!$Duel -and $Size -le 3
    $proofs=[regex]::Matches($Body,'FRONTIER_C10 PROOF casts=(\d+) paused=(\d+) barrel=(\d+) shared=(\d+) heals=(\d+) shields=(\d+) simultaneous=(\d+)\b')
    $expectedProofs=if ($server) { $scenarioMaps.Count } else { 0 }
    if ($proofs.Count -ne $expectedProofs -or [regex]::Matches($Body,'FRONTIER_C10 PROOF\b').Count -ne $expectedProofs) {
        throw "Unexpected number of combat proofs in $($Row.Path)"
    }
    $expected=$scenarioMaps -join ','
    $passes=[regex]::Matches($Body,"FRONTIER_LINK PASS map=(\d+) party=$Size\b")
    if ((($passes | ForEach-Object {$_.Groups[1].Value}) -join ',') -ne $expected -or
        [regex]::Matches($Body,'FRONTIER_LINK PASS\b').Count -ne $scenarioMaps.Count -or $Body -match 'FRONTIER_LINK LEFT\b') {
        throw "Missing, duplicate, reordered or wrong link outcome in $($Row.Path)"
    }
    foreach ($event in 'READY','MATCH','RESULT') {
        if ([regex]::Matches($Body,"FRONTIER_LINK $event\b").Count -ne $expectedProofs) {
            throw "Unexpected number of $event events in $($Row.Path)"
        }
    }
    if ($server) {
        $waves=if ($pve) { 3 } else { 0 }
        if ([regex]::Matches($Body,'FRONTIER_LINK_BLAST PASS pilot=525\.0 target=600\.0 outer=1000\.0 bursts=1\b').Count -ne $scenarioMaps.Count) {
            throw "Missing or incorrect barrel damage, radius or single-explosion proof in $($Row.Path)"
        }
        if ([regex]::Matches($Body,'FRONTIER_FIELDS PASS\b').Count -ne $scenarioMaps.Count) {
            throw "Missing support recipient audit in $($Row.Path)"
        }
        # A missing switch on the authority must not let an accelerated run
        # count as full durability for the three trios and final boss.
        if ($FullEncounter -and $pve) {
            $spawns=[regex]::Matches($Body,'FRONTIER_ENCOUNTER stage=[1-3] boss=([01]) [^\r\n]*?short=0\b')
            if ($spawns.Count -ne 10*$scenarioMaps.Count -or
                @($spawns | Where-Object { $_.Groups[1].Value -eq '1' }).Count -ne $scenarioMaps.Count -or
                [regex]::Matches($Body,'FRONTIER_ENCOUNTER\b').Count -ne $spawns.Count) {
                throw "Expected full durability for every wave and boss in $($Row.Path)"
            }
        }
        $starts=[regex]::Matches($Body,"FRONTIER_LINK READY map=(\d+) party=$Size server=1\b")
        if ((($starts | ForEach-Object {$_.Groups[1].Value}) -join ',') -ne $expected) {
            throw "Incorrect server travel order in $($Row.Path)"
        }
        $winningSide=if ($Duel) { '[012]' } else { '0' }
        if ($Duel) {
            $duelStarts=[regex]::Matches($Body,'FRONTIER_DUEL READY gap=(\d+)\b')
            $duelEnds=[regex]::Matches($Body,'FRONTIER_DUEL END map=(\d+) hits=([1-9]\d*),([1-9]\d*) lives=([0-3]),([0-3]) winner=([012])\b')
            if ($duelStarts.Count -ne $scenarioMaps.Count -or $duelEnds.Count -ne $scenarioMaps.Count -or
                $Body -match 'FRONTIER_ENCOUNTER\b|FRONTIER_LINK WATCH\b') { throw "Duel roster, two-way hits or mode mismatch in $($Row.Path)" }
            for ($i=0;$i -lt $duelEnds.Count;$i++) {
                $d=$duelEnds[$i].Groups
                $left=[int]$d[4].Value; $right=[int]$d[5].Value
                $outcome=if ($left) { 0 } elseif ($right) { 1 } else { 2 }
                if ([int]$duelStarts[$i].Groups[1].Value -lt 350 -or [int]$d[1].Value -ne $scenarioMaps[$i] -or
                    ($left -and $right) -or [int]$d[6].Value -ne $outcome) { throw "Invalid duel outcome $($duelEnds[$i].Value)" }
                Write-FrontierC10Status $duelEnds[$i].Value
            }
        }
        foreach ($pattern in @("FRONTIER_LINK MATCH hits=[1-9]\d* waves=$waves winner=$winningSide\b",
                               "FRONTIER_LINK RESULT winner=$winningSide published=$Size\b")) {
            if ([regex]::Matches($Body,$pattern).Count -ne $scenarioMaps.Count) { throw "Expected $pattern per map in $($Row.Path)" }
        }
        for ($i=0;$i -lt $proofs.Count;$i++) {
            $proof=$proofs[$i]
            $p=$proof.Groups
            if ([int]$p[1].Value -ne $Size -or ![int]$p[2].Value -or
                ($pve -and ([int]$p[3].Value -lt 2 -or [int]$p[4].Value -lt 2 -or ![int]$p[5].Value -or ![int]$p[6].Value -or
                    [int]$p[7].Value -lt 2 -or [int]$p[7].Value -gt [int]$p[4].Value))) {
                throw "Insufficient evidence '$($proof.Value)' in $($Row.Path)"
            }
            $evidence[$scenarioMaps[$i]]=$proof.Value
        }
    }
    $results=[regex]::Matches($Body,'FRONTIER_C10 PASS map=(\d+) seat=(-?\d+) blasts=(\d+) boss=(\d+) digest=([0-9A-Fa-f]{8}) role=(-?\d+)\b')
    if ($results.Count -ne $scenarioMaps.Count -or [regex]::Matches($Body,'FRONTIER_C10 PASS\b').Count -ne $scenarioMaps.Count) {
        throw "Missing or duplicate C10 outcome in $($Row.Path)"
    }
    for ($i=0;$i -lt $results.Count;$i++) {
        $m=$scenarioMaps[$i]
        $fields=$results[$i].Groups
        $seat=[int]$fields[2].Value
        $digest=$fields[5].Value
        $role=[int]$fields[6].Value
        if ([int]$fields[1].Value -ne $m -or [int]$fields[3].Value -ne [int]$pve -or [int]$fields[4].Value -ne [int]$pve -or
            ($server -and ($seat -ne -1 -or $role -ne -1)) -or (!$server -and ($seat -lt 0 -or $seat -ge $Size -or $role -ne $Row.Pilot))) {
            throw "Incorrect combat outcome '$($results[$i].Value)' in $($Row.Path)"
        }
        if ($seen[$m].ContainsKey($seat) -or ($digests.ContainsKey($m) -and $digests[$m] -ne $digest)) {
            throw "Duplicate seat or divergent final state on map $m in $($Row.Path)"
        }
        $seen[$m][$seat]=$role
        $digests[$m]=$digest
    }
}

function Invoke-FrontierC10Scenario([int]$Round,[int[]]$ScenarioMaps,[int]$Size) {
    $case=if ($Duel) { "Duel-R$Round-M$($ScenarioMaps[0])" } else { "P$Size-R$Round-M$($ScenarioMaps[0])" }
    $accounts=Join-Path $profiles $case
    $mailbox=Join-Path $accounts 'Saved\C10\FrontierDeferred'
    [void][IO.Directory]::CreateDirectory($mailbox)
    $roles=if ($Duel) { @(1,1) } elseif ($Size -le 3) { @(2,3,$ThirdPilot) } else { @(2,3,4,0,1,5,3,2,4,1) }
    $jobs=[Collections.Generic.List[object]]::new()
    $seen=@{}
    $digests=@{}
    $evidence=@{}
    foreach ($m in $ScenarioMaps) { $seen[$m]=@{} }
    $clock=[Diagnostics.Stopwatch]::StartNew()
    try {
        $leader=Start-FrontierC10Process 0 1
        Wait-FrontierC10Ready $leader
        for ($number=1;$number -le $Size;$number++) {
            Assert-FrontierC10Time
            [void](Start-FrontierC10Process $number $roles[$number-1])
        }
        do {
            Assert-FrontierC10Time
            $running=$false
            foreach ($job in $jobs) {
                if ($job.Checked) { continue }
                if (!$job.Run.HasExited) { $running=$true; continue }
                $body=Read-FrontierC10Log $job.Path
                $problem=[regex]::Match($body,$errorPattern)
                if ($job.Run.ExitCode -ne 0 -or $problem.Success) { throw "Exit $($job.Run.ExitCode) $($problem.Value) in $($job.Path)" }
                Assert-FrontierC10Transcript $job $body
                if ($job.Side -eq 'Join' -and !(Test-Path -LiteralPath (Join-Path $job.UserDir 'Saved\SaveGames\FrontierCareer_Journal.sav') -PathType Leaf)) {
                    throw "Missing independent career in $($job.UserDir)"
                }
                $job.Checked=$true
            }
            if ($running) { Start-Sleep -Milliseconds 100 }
        } while ($running)
        $receipts=@(Get-ChildItem -LiteralPath $mailbox -Filter '*.outcome' -Recurse -File)
        $owners=@($receipts | Group-Object -Property DirectoryName)
        $runs=@($receipts | Group-Object -Property BaseName)
        if ($owners.Count -ne $Size -or $runs.Count -ne $ScenarioMaps.Count -or
            ($owners | Where-Object { $_.Count -ne $ScenarioMaps.Count }) -or ($runs | Where-Object { $_.Count -ne $Size }) -or
            (Get-ChildItem -LiteralPath $accounts -Filter '*.claim' -Recurse -File)) {
            throw "Incorrect number of personal outcomes or unclaimed reward in $accounts"
        }
        foreach ($m in $ScenarioMaps) {
            if ($seen[$m].Count -ne $Size+1) { throw "Incomplete roster on map $m in $case" }
            Write-FrontierC10Status "AGREE party=$Size round=$Round map=$m digest=$($digests[$m]) $($evidence[$m])"
        }
        Write-FrontierC10Status "PASS $case processes=$($jobs.Count) receipts=$($receipts.Count) elapsedMs=$($clock.ElapsedMilliseconds)"
    } catch {
        Write-FrontierC10Status "FAIL $case $($_.Exception.Message)"
        throw
    } finally {
        foreach ($job in $jobs) {
            try { if (!$job.Run.HasExited) { $job.Run.Kill(); [void]$job.Run.WaitForExit(5000) } }
            catch { Write-Warning "PID $($job.Run.Id) cleanup: $($_.Exception.Message)" }
            finally { $job.Run.Dispose() }
        }
    }
}

foreach ($count in $Party) {
    for ($iteration=1;$iteration -le $Rounds;++$iteration) {
        if ($Travel) { Invoke-FrontierC10Scenario $iteration $Maps $count }
        else { foreach ($mission in $Maps) { Invoke-FrontierC10Scenario $iteration @($mission) $count } }
    }
}
Write-FrontierC10Status "COMPLETE scenarios=$($Maps.Count*$Party.Count*$Rounds) index=$index"
