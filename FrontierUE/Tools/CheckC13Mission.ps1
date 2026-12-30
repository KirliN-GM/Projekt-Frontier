#Requires -Version 7.4
# Loopback-only test. The default directory uses an in-memory database. Never put
# credentials in command lines, the game URL, reports or shared mailboxes.
[CmdletBinding()]
param(
    [ValidateRange(1,21)][int]$Map=15,
    [ValidateSet(2,3)][int]$Party=3,
    [ValidateSet('Run','Host','Client','Chest','Observer','Restart')][string]$Scenario='Run',
    [ValidateRange(1024,65490)][int]$Port=28891,
    [string]$Engine="$env:USERPROFILE\Epic Games\UE_5.9\Engine",
    [switch]$Full,
    [switch]$SameClass,
    [int[]]$TeamRoles,
    [ValidateRange(-1,2)][int]$GearTier=-1,
    [switch]$InterruptAuthority,
    [ValidateSet('Transit','Kit','Commit','Receipt')][string]$RestartAt='Transit',
    [switch]$RestartDirectoryWithServer,
    [switch]$PersistDirectory
)
$ErrorActionPreference='Stop'
if ($RestartDirectoryWithServer -and (!$PersistDirectory -or $Scenario -ne 'Restart')) {
    throw 'Directory failover requires Restart and PersistDirectory.'
}
if ($Map -eq 16) { throw 'Map 16 is retired.' }
if ($PSBoundParameters.ContainsKey('TeamRoles')) {
    if ($SameClass -or $TeamRoles.Count -ne $Party -or @($TeamRoles | Where-Object { $_ -notin (0..5) }).Count) {
        throw 'Pass one class index (0..5) per slot. Do not combine TeamRoles and SameClass.'
    }
    $SameClass=(@($TeamRoles | Select-Object -Unique).Count -eq 1)
}
$python=Join-Path $Engine 'Binaries\ThirdParty\Python3\3.13\Win64\python.exe'
$server=Join-Path $PSScriptRoot 'C13\server.py'
$root=Split-Path -Parent $PSScriptRoot
$job=Join-Path $root ('Saved\WindowsQA\C13Mission-'+[guid]::NewGuid().ToString('N'))
if (Test-Path -LiteralPath $job) { throw 'C13 test directory already exists.' }
[void][IO.Directory]::CreateDirectory($job)

function Invoke-FrontierDirectory {
    param([string]$Route,[hashtable]$Payload,[int]$Index=-1,[int]$Expected=200,[string]$Refusal='',[switch]$Authority)
    $headers=@{}
    if ($Authority) { $headers.Authorization='Bearer '+$key }
    elseif ($Index -ge 0) { $headers.Authorization='Bearer '+$sessions[$Index] }
    $json=ConvertTo-Json -InputObject $Payload -Compress
    $uri="http://127.0.0.1:$apiPort/v1/$Route"
    $reply=Invoke-RestMethod -Method Post -Uri $uri -NoProxy -MaximumRedirection 0 -Headers $headers -Body $json `
        -ContentType 'application/json' -TimeoutSec 6 -SkipHttpErrorCheck -StatusCodeVariable code -Verbose:$false -Debug:$false
    if ($code -ne $Expected -or ($Refusal -and $reply.error -cne $Refusal)) {
        throw "C13 $Route returned unexpected response for test participant $Index (HTTP $code, expected $Expected)."
    }
    return $reply
}

function Stop-FrontierDirectoryService {
    param([System.Diagnostics.Process]$Process)
    if (!$Process) { return }
    try {
        if (!$Process.HasExited) { $Process.Kill() }
        $Process.WaitForExit()
    }
    finally { $Process.Dispose() }
}

function Start-FrontierDirectoryService {
    param([ValidateSet('initial','recovered','midmission')][string]$Phase)
    $arguments="-B -E -s -u ""$server"" --port 0"
    if ($PersistDirectory) { $arguments+=" --database ""$database""" }
    $stdout=Join-Path $job "$Phase-port.txt"
    $stderr=Join-Path $job "$Phase-service.log"
    $service=Start-Process -FilePath $python -ArgumentList $arguments -WorkingDirectory (Split-Path $server) `
        -PassThru -WindowStyle Hidden -Environment @{FRONTIER_C13_SERVER_KEY=$key} `
        -RedirectStandardOutput $stdout -RedirectStandardError $stderr
    try {
        $until=[DateTime]::UtcNow.AddSeconds(45)
        do {
            if ($service.HasExited -or [DateTime]::UtcNow -gt $until) { throw "No C13 service, see $stderr" }
            Start-Sleep -Milliseconds 100
            $ready=Get-Content -LiteralPath $stdout -First 1
        } until ($ready -and $ready -cmatch '^PORT=(\d+)$')
        $endpointPort=[int]$Matches[1]
        if ($endpointPort -lt 1024 -or $endpointPort -gt 65535) { throw 'Invalid directory port.' }
        $health=Invoke-RestMethod -Uri "http://127.0.0.1:$endpointPort/health" -NoProxy -MaximumRedirection 0 `
            -TimeoutSec 6 -Verbose:$false -Debug:$false
        if ($health.schema -ne 4 -or $health.version -cne $version) { throw 'Incompatible directory.' }
        return [pscustomobject]@{Process=$service;Port=$endpointPort}
    }
    catch {
        Stop-FrontierDirectoryService $service
        throw
    }
}

$version='0.1.13'
$key=[Convert]::ToHexString([Security.Cryptography.RandomNumberGenerator]::GetBytes(32)).ToLowerInvariant()
$database=Join-Path $job 'local.sqlite'
$services=@{Active=$null}
try {
    $services.Active=Start-FrontierDirectoryService initial
    $apiPort=$services.Active.Port

    # The last participant is an outsider. Index zero is always the lobby host.
    $sessions=[string[]]::new($Party+1)
    $ids=[int[]]::new($Party+1)
    $roles=[int[]]::new($Party)
    $tickets=[string[]]::new($Party)
    for ($i=0; $i -le $Party; $i++) {
        $profile=Invoke-FrontierDirectory register @{name="Pilot$($i+1)QA";version=$version}
        if ($profile.token -cnotmatch '^[A-Za-z0-9_-]{43}$' -or $profile.id -le 0 -or $ids -contains $profile.id) {
            throw 'Invalid disposable account.'
        }
        $ids[$i]=$profile.id
        $sessions[$i]=$profile.token
        if ($i -lt $Party) { $roles[$i]=if ($TeamRoles) { $TeamRoles[$i] } elseif ($SameClass) { 2 } else { 2+$i } }
    }
    $lobby=[int](Invoke-FrontierDirectory create @{map=$Map;role=$roles[0];pin='042'} 0).lobby
    if ($lobby -lt 1) { throw 'Invalid lobby.' }
    for ($i=1; $i -lt $Party; $i++) {
        $join=Invoke-FrontierDirectory join @{lobby=$lobby;role=$roles[$i];pin='042'} $i
        if ($join.lobby -ne $lobby -or $join.players -ne ($i+1)) { throw 'Wrong lobby membership.' }
    }
    for ($i=0; $i -lt $Party; $i++) {
        if ($i -eq ($Party-1)) {
            [void](Invoke-FrontierDirectory start @{lobby=$lobby} 0 409 unready)
        }
        [void](Invoke-FrontierDirectory ready @{lobby=$lobby;ready=$true} $i)
    }
    [void](Invoke-FrontierDirectory start @{lobby=$lobby} 1 403 host)
    $start=Invoke-FrontierDirectory start @{lobby=$lobby} 0
    $mission=$start.mission
    if ($start.lobby -ne $lobby -or $mission -cnotmatch '^[a-f0-9]{32}$') { throw 'Invalid mission assignment.' }
    $query=@{mission=$mission}
    [void](Invoke-FrontierDirectory ticket $query $Party 403 membership)
    [void](Invoke-FrontierDirectory handoff @{mission=$mission;lobby=$lobby} 0 403 authority)
    [void](Invoke-FrontierDirectory finish @{mission=$mission;lobby=$lobby;won=$true;eligible=@($ids[0])} 0 403 authority)
    [void](Invoke-FrontierDirectory result $query 0 409 pending)
    for ($i=0; $i -lt $Party; $i++) {
        $current=Invoke-FrontierDirectory current @{} $i
        $claim=Invoke-FrontierDirectory ticket $query $i
        if ($current.mission -cne $mission -or $current.map -ne $Map -or $current.lobby -ne $lobby -or
            $claim.id -ne $ids[$i] -or $claim.role -ne $roles[$i] -or
            $claim.ticket -cnotmatch '^[a-f0-9]{32}$' -or $tickets -contains $claim.ticket) {
            throw "Wrong mission assignment for test participant $i."
        }
        $tickets[$i]=$claim.ticket
    }
    $directory=@{ApiPort=$apiPort; Mission=$mission; Lobby=$lobby; Key=$key; Tickets=$tickets; Roles=$roles}
    $directory.Claim=[guid]::NewGuid().ToString('N')
    if ($RestartDirectoryWithServer) {
        $directory.OnRestart={
            if (!$services.Active.Process -or $services.Active.Process.HasExited) { throw 'Directory was not running' }
            Stop-FrontierDirectoryService $services.Active.Process
            $services.Active=$null
            $services.Active=Start-FrontierDirectoryService midmission
            $directory.ApiPort=$services.Active.Port
            Write-Host 'C13 CATALOG REOPENED with replacement authority'
        }
    }
    if ($Scenario -eq 'Observer') {
        $directory.OnObserver={
            $observer=$Party-1
            [void](Invoke-FrontierDirectory result $query $observer 409 pending)
            $another=(Invoke-FrontierDirectory create @{map=3;role=1} $Party).lobby
            $newTeam=Invoke-FrontierDirectory join @{lobby=$another;role=1} $observer
            if ($newTeam.lobby -ne $another -or $newTeam.players -ne 2) { throw 'Observer could not requeue' }
            Write-Host 'C13 REQUEUED while original mission pending'
        }
    }
    & "$PSScriptRoot\CheckC11.ps1" -Map $Map -Party $Party -Port $Port -Scenario $Scenario -Engine $Engine -Full:$Full -Directory $directory -GearTier $GearTier -RestartAt $RestartAt -InterruptAuthority:$InterruptAuthority

    if ($PersistDirectory) {
        # The result must remain available when neither the original HTTP
        # service nor the UE server is running. Never restore from a response.
        Stop-FrontierDirectoryService $services.Active.Process
        $services.Active=$null
        if (!(Test-Path -LiteralPath $database -PathType Leaf)) { throw 'Missing C13 fixture database.' }
        $services.Active=Start-FrontierDirectoryService recovered
        $apiPort=$services.Active.Port
        $directory.ApiPort=$apiPort
        $handoff=@{mission=$mission;lobby=$lobby;claim=$directory.Claim}
        $receipt=Invoke-FrontierDirectory handoff $handoff -Authority
        $paid=$Party-[int]($Scenario -eq 'Host')
        if ($receipt.finished -isnot [bool] -or !$receipt.finished -or $receipt.mission -cne $mission -or
            $receipt.map -ne $Map -or $receipt.lobby -ne $lobby -or $receipt.won -isnot [bool] -or
            !$receipt.won -or $receipt.rewards -ne $paid -or $receipt.PSObject.Properties['members']) {
            throw 'Invalid persisted C13 outcome.'
        }
        $eligibleIds=@(for ($i=0; $i -lt $Party; $i++) {
            if ($i -gt 0 -or $Scenario -ne 'Host') { $ids[$i] }
        })
        $repeat=Invoke-FrontierDirectory finish ($handoff+@{won=$true;eligible=$eligibleIds}) -Authority
        if ($repeat.duplicate -isnot [bool] -or !$repeat.duplicate -or
            $repeat.mission -cne $mission -or $repeat.rewards -ne $paid) {
            throw 'C13 result replay did not return the same receipt.'
        }
        [void](Invoke-FrontierDirectory finish ($handoff+@{won=$false;eligible=@()}) -Authority -Expected 409 -Refusal conflict)
        Write-Host "C13 CATALOG RESTORED seats=$Party rewards=$paid duplicate=1 conflictRejected=1"
    }

    # A host abandoning a live character forfeits the chest. Team victory
    # and individual eligibility are separate fields even for this player.
    if ($Scenario -eq 'Host') {
        [void](Invoke-FrontierDirectory create @{map=3;role=1} 0 403 penalty)
    }
    if ($Scenario -eq 'Observer') {
        $secondRoom=Invoke-FrontierDirectory room @{} ($Party-1)
        if ($secondRoom.members.Count -ne 2 -or $secondRoom.lobby -eq $lobby) { throw 'Observer lost the second lobby' }
    }
    $rewards=0
    for ($i=0; $i -lt $Party; $i++) {
        $result=Invoke-FrontierDirectory result $query $i
        $eligible=($Scenario -ne 'Host' -or $i -ne 0)
        if ($result.mission -cne $mission -or $result.map -ne $Map -or
            $result.won -isnot [bool] -or !$result.won -or
            $result.reward -isnot [bool] -or $result.reward -ne $eligible) {
            throw "Wrong mission result for participant $i."
        }
        $rewards+=[int]$result.reward
        [void](Invoke-FrontierDirectory ticket $query $i 404 mission)
    }
    [void](Invoke-FrontierDirectory result $query $Party 403 membership)
    Write-Host "C13 MISSION PASS map=$Map party=$Party scenario=$Scenario full=$Full sameClass=$SameClass rewards=$rewards roles=$($roles -join ',') gear=$GearTier persisted=$PersistDirectory"
}
finally {
    if ($services.Active) { Stop-FrontierDirectoryService $services.Active.Process }
    # Keep diagnostic metadata only. The directory is a new GUID for this
    # run. Never traverse the tree or clean up another run's test fixture.
    if ($PersistDirectory) {
        foreach ($suffix in '','-journal','-wal','-shm') {
            $file=$database+$suffix
            if (Test-Path -LiteralPath $file -PathType Leaf) {
                Remove-Item -LiteralPath $file -ErrorAction Stop
            }
        }
    }
}
