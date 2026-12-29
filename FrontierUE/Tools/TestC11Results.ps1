# Re-read completed local UE tests without opening the editor or any live profile.
# Never output private player keys, local path names or session tickets.
[CmdletBinding()]
param([Parameter(Mandatory=$true)][ValidatePattern('^C11_[a-f0-9]{8}$')][string[]]$Suites)
$ErrorActionPreference='Stop'
$Root=Split-Path -Parent $PSScriptRoot
$Count=0
$Missions=0
$Receipts=0
$TotalDeaths=0
$TotalRespawns=0
$TotalEliminations=0
function Assert-FrontierRecord([bool]$Passed,[string]$Label) {
    if (!$Passed) { throw "C11 evidence mismatch $Suite map=$Map $Label" }
    $script:Count++
}
# Same bounded CRC-32 check as FCrc::MemCrc32 on the authoritative outcome.
# This is an integrity test for partial writes, never authentication.
$Lookup=foreach($I in 0..255) {
    $Value=[uint32]$I
    for ($J=0;$J -lt 8;$J++) {
        $Value=if ($Value -band 1) { ($Value -shr 1) -bxor [uint32]3988292384 } else { $Value -shr 1 }
    }
    $Value
}
function Test-FrontierIntegrity([byte[]]$Buffer) {
    $State=[uint32]::MaxValue
    for($Offset=0;$Offset -lt $Buffer.Length-4;$Offset++) {
        $State=($State -shr 8) -bxor $Lookup[(($State -bxor $Buffer[$Offset]) -band 255)]
    }
    return (($State -bxor [uint32]::MaxValue) -eq [BitConverter]::ToUInt32($Buffer,$Buffer.Length-4))
}
if (@($Suites | Sort-Object -Unique).Count -ne $Suites.Count) { throw 'Duplicate suite' }
foreach ($Suite in $Suites) {
    $Folder=Join-Path $Root "Saved\$Suite"
    $Table=Import-Csv -LiteralPath (Join-Path $Folder 'proofs.csv')
    $Logs=@(Get-ChildItem -LiteralPath $Folder -Filter '*.log' -File | Sort-Object Name)
    $HostLogs=@($Logs | Where-Object {$_.Name -match '^0-'})
    $Transcript=($HostLogs | ForEach-Object {[IO.File]::ReadAllText($_.FullName)}) -join [Environment]::NewLine
    $Clients=($Logs | Where-Object {$_.Name -notmatch '^0-'} | ForEach-Object {[IO.File]::ReadAllText($_.FullName)}) -join [Environment]::NewLine
    $Lost=[int]($Transcript -match 'FRONTIER_C11 EXIT seat=0 lives=[1-3]')
    if ($Transcript -notmatch 'FRONTIER_LINK READY map=\d+ party=([23]) server=1') { throw 'No local authority' }
    $Party=[int]$Matches[1]
    $MapList=@($Table.Map | Sort-Object -Unique)
    $Map=0
    Assert-FrontierRecord (@(Get-ChildItem -LiteralPath $Folder -Filter '*.claim' -File -Recurse).Count -eq 0) 'pending outcomes'
    Assert-FrontierRecord ([regex]::Matches($Clients,'FRONTIER_C11 CLAIM granted=1 already=0 failed=0').Count -eq ($Party-$Lost)*$MapList.Count) 'grant count'
    Assert-FrontierRecord ($Clients -notmatch 'FRONTIER_C11 CLAIM .+ failed=[1-9]') 'failed receipts'
    if ($Transcript -match 'FRONTIER_C11 ACTIONS') {
        $Ready=(1 -shl $Party)-1
        Assert-FrontierRecord ([regex]::Matches($Transcript,"FRONTIER_C11 ACTIONS jumps=$Ready ").Count -eq $MapList.Count) 'jump acceptance'
        Assert-FrontierRecord ([regex]::Matches($Clients,'FRONTIER_C11 ACTIONS .+ replay=1').Count -eq ($Party-$Lost)*$MapList.Count) 'replay guard count'
    }
    if ($Transcript -match 'FRONTIER_ENCOUNTER .+ short=0') {
        Assert-FrontierRecord ([regex]::Matches($Clients,'FRONTIER_FLIGHT END map=\d+ pickup=0 skipped=0').Count -eq $Party) 'arrival'
        Assert-FrontierRecord ([regex]::Matches($Clients,'FRONTIER_FLIGHT END map=\d+ pickup=1 skipped=0').Count -eq $Party) 'extraction'
    }
    if ($Clients -match 'FRONTIER_C11 BREAK client=1') {
        Assert-FrontierRecord ([regex]::Matches($Transcript,'FRONTIER_C11 REJOIN seat=1 stage=2').Count -eq 1) 'client reconnect'
    }
    if ($Clients -match 'FRONTIER_C11 BREAK chest=1') {
        Assert-FrontierRecord ([regex]::Matches($Clients,'FRONTIER_C11 CLAIM granted=0 already=1 failed=0').Count -eq 1) 'interrupted chest replay'
    }
    if ($Transcript -match 'FRONTIER_C11 BREAK server=1') {
        Assert-FrontierRecord ($Transcript -match 'RESTORED stage=2 phase=4 mask=3') 'wrong server checkpoint'
        Assert-FrontierRecord ([regex]::Matches($Transcript,'FRONTIER_C11 REJOIN seat=\d stage=2').Count -eq $Party) 'missing reconnect'
    }
    if ($Lost) { Assert-FrontierRecord ($Clients -match 'HOST LEFT penalty=180') 'forfeit penalty' }
    $Outcomes=foreach($File in (Get-ChildItem -LiteralPath (Join-Path $Folder 'FrontierDeferred') -Filter '*.outcome' -Recurse -File)) {
        # FrontierDeferred::Transfer layout. C++ already checks the CRC on each claim.
        $Bytes=[IO.File]::ReadAllBytes($File.FullName)
        Assert-FrontierRecord ($Bytes.Length -ge 86 -and [BitConverter]::ToUInt32($Bytes,0) -eq 0x46514401) 'outcome schema'
        Assert-FrontierRecord ([BitConverter]::ToInt32($Bytes,45) -eq $Party -and [BitConverter]::ToInt32($Bytes,49) -eq 0 -and $Bytes[53] -eq 0) 'wrong mode or party'
        Assert-FrontierRecord (Test-FrontierIntegrity $Bytes) 'interrupted outcome'
        $Win=($Bytes[4] -eq 3)
        $Tasks=[BitConverter]::ToInt32($Bytes,66)
        $Deaths=[BitConverter]::ToInt32($Bytes,70)
        $Kills=[BitConverter]::ToInt32($Bytes,78)
        Assert-FrontierRecord ($Bytes.Length -eq 86+4*$Kills) 'wrong outcome length'
        Assert-FrontierRecord ($Deaths -in 0,1,2,3) 'lives'
        if ($Win) {
            Assert-FrontierRecord ($Tasks -eq 3 -and $Kills -eq 9) 'terminals or eligible enemies'
            Assert-FrontierRecord ([BitConverter]::ToInt32($Bytes,54) -gt 0) 'victory XP'
        } else {
            Assert-FrontierRecord ($Bytes[4] -eq 4 -and $Kills -eq 0 -and $Tasks -eq 0) 'forfeit outcome'
        }
        [pscustomobject]@{ Map=[BitConverter]::ToInt32($Bytes,37); Owner=$File.Directory.Name; Session=$File.BaseName; Role=[BitConverter]::ToInt32($Bytes,41); Win=[int]$Win; Deaths=$Deaths }
    }
    Assert-FrontierRecord (@($Outcomes).Count -eq $Party*$MapList.Count) 'missing or duplicated outcome'
    foreach ($Map in $MapList) {
        $Rows=@($Table | Where-Object {$_.Map -eq $Map})
        $Receivers=@($Outcomes | Where-Object {$_.Map -eq [int]$Map})
        Assert-FrontierRecord ($Rows.Count -eq 1+$Party-$Lost -and @($Rows.Seat | Sort-Object -Unique).Count -eq $Rows.Count) 'mission membership'
        Assert-FrontierRecord (@($Rows.Digest | Sort-Object -Unique).Count -eq 1) 'authority state divergence'
        Assert-FrontierRecord ($Receivers.Count -eq $Party -and @($Receivers.Owner | Sort-Object -Unique).Count -eq $Party) 'one outcome per profile'
        Assert-FrontierRecord (@($Receivers.Session | Sort-Object -Unique).Count -eq 1) 'session identity'
        Assert-FrontierRecord (@($Receivers | Where-Object {$_.Win}).Count -eq $Party-$Lost) 'paid pilot count'
        Assert-FrontierRecord ((($Receivers.Role | Sort-Object) -join ',') -eq $(if ($Party -eq 2) {'2,3'} else {'2,3,4'})) 'class binding'
        if ([int]$Map -ge 12) { Assert-FrontierRecord (@($Rows | Where-Object {$_.Split -ne '1'}).Count -eq 0) 'separate decks' }
        $Missions++
        $Receipts+=$Party-$Lost
    }
    # In the shipped diagnostic format PASS.deaths denotes successful respawns.
    # Count deaths (including the last one) on the authority, never the peers.
    $Fatalities=[regex]::Matches($Transcript,'FRONTIER_LINK DEATH seat=\d+ team=0 lives=[012]').Count
    $Respawns=[regex]::Matches($Transcript,'FRONTIER_C11 RESPAWN seat=\d+ stage=\d+ lives=[12]').Count
    $Eliminations=[regex]::Matches($Transcript,'FRONTIER_LINK DEATH seat=\d+ team=0 lives=0').Count
    $AuthoritativeRows=@($Table | Where-Object {$_.Seat -eq '-1'})
    Assert-FrontierRecord ($Fatalities -eq ($Outcomes | Measure-Object -Property Deaths -Sum).Sum) 'death count'
    Assert-FrontierRecord ($Eliminations -eq @($Outcomes | Where-Object {$_.Deaths -eq 3}).Count) 'final death count'
    Assert-FrontierRecord ($Respawns -eq ($AuthoritativeRows | Measure-Object -Property Respawns -Sum).Sum) 'respawn count'
    Assert-FrontierRecord ($Fatalities -eq $Respawns+$Eliminations) 'unaccounted death'
    $TotalDeaths+=$Fatalities
    $TotalRespawns+=$Respawns
    $TotalEliminations+=$Eliminations
    "C11 $Suite maps=$($MapList.Count) party=$Party exits=$Lost deaths=$Fatalities respawns=$Respawns eliminated=$Eliminations"
}
"C11 AUDIT PASS suites=$($Suites.Count) maps=$Missions personal=$Receipts checks=$Count deaths=$TotalDeaths respawns=$TotalRespawns eliminated=$TotalEliminations"
