#Requires -Version 7.4
# Loopback-only test. The directory uses an in-memory database. Never put
# credentials in command lines, the game URL, reports or shared mailboxes.
[CmdletBinding()]
param(
    [ValidateRange(1,21)][int]$Map=15,
    [ValidateSet(2,3)][int]$Party=3,
    [ValidateSet('Run','Host','Client','Chest','Observer')][string]$Scenario='Run',
    [ValidateRange(1024,65490)][int]$Port=28891,
    [string]$Engine="$env:USERPROFILE\Epic Games\UE_5.9\Engine",
    [switch]$Full,
    [switch]$SameClass,
    [int[]]$TeamRoles
)
$ErrorActionPreference='Stop'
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
[void][IO.Directory]::CreateDirectory($job)

function Invoke-FrontierDirectory {
    param([string]$Route,[hashtable]$Payload,[int]$Index=-1,[int]$Expected=200,[string]$Refusal='')
    $headers=@{}
    if ($Index -ge 0) { $headers.Authorization='Bearer '+$sessions[$Index] }
    $json=ConvertTo-Json -InputObject $Payload -Compress
    $uri="http://127.0.0.1:$apiPort/v1/$Route"
    $reply=Invoke-RestMethod -Method Post -Uri $uri -NoProxy -MaximumRedirection 0 -Headers $headers -Body $json `
        -ContentType 'application/json' -TimeoutSec 6 -SkipHttpErrorCheck -StatusCodeVariable code -Verbose:$false -Debug:$false
    if ($code -ne $Expected -or ($Refusal -and $reply.error -cne $Refusal)) {
        throw "C13 $Route returned unexpected response for test participant $Index (HTTP $code, expected $Expected)."
    }
    return $reply
}

$key=[Convert]::ToHexString([Security.Cryptography.RandomNumberGenerator]::GetBytes(32)).ToLowerInvariant()
$lab=Start-Process -FilePath $python -ArgumentList "-B -E -s -u ""$server"" --port 0" -WorkingDirectory (Split-Path $server) `
    -PassThru -WindowStyle Hidden -Environment @{FRONTIER_C13_SERVER_KEY=$key} `
    -RedirectStandardOutput "$job\port.txt" -RedirectStandardError "$job\service.log"
try {
    $until=[DateTime]::UtcNow.AddSeconds(45)
    do {
        if ($lab.HasExited -or [DateTime]::UtcNow -gt $until) { throw "No C13 service, see $job\service.log" }
        Start-Sleep -Milliseconds 100
        $ready=Get-Content -LiteralPath "$job\port.txt" -First 1
    } until ($ready -and $ready -cmatch '^PORT=(\d+)$')
    $apiPort=[int]$Matches[1]
    if ($apiPort -lt 1024 -or $apiPort -gt 65535) { throw 'Invalid directory port.' }

    # The last participant is an outsider. Index zero is always the lobby host.
    $sessions=[string[]]::new($Party+1)
    $ids=[int[]]::new($Party+1)
    $roles=[int[]]::new($Party)
    $tickets=[string[]]::new($Party)
    for ($i=0; $i -le $Party; $i++) {
        $profile=Invoke-FrontierDirectory register @{name="Pilot$($i+1)QA";version='0.1.12'}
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
    & "$PSScriptRoot\CheckC11.ps1" -Map $Map -Party $Party -Port $Port -Scenario $Scenario -Engine $Engine -Full:$Full -Directory $directory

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
    Write-Host "C13 MISSION PASS map=$Map party=$Party scenario=$Scenario full=$Full sameClass=$SameClass rewards=$rewards roles=$($roles -join ',')"
}
finally {
    if (!$lab.HasExited) { $lab.Kill(); $lab.WaitForExit() }
    $lab.Dispose()
}
