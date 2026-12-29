# Recheck UE loopback recordings. Never publish raw logs, keys or profile paths.
[CmdletBinding()]
param(
    [Parameter(Mandatory=$true)][ValidatePattern('^C11_[a-f0-9]{8}$')][string[]]$Suites,
    [switch]$RequireCoverage
)
$ErrorActionPreference='Stop'
$Root=Split-Path -Parent $PSScriptRoot
$Culture=[Globalization.CultureInfo]::InvariantCulture
$AllMaps=@(1..15)+@(17..21)
$CsvOptions=@{}
if ($PSVersionTable.PSVersion.Major -lt 6) { $CsvOptions.NoTypeInformation=$true }
$Network=[Collections.Generic.List[object]]::new()
$Profiles=[Collections.Generic.List[object]]::new()
$Rows=[Collections.Generic.List[object]]::new()
$Checks=0

function Assert-FrontierLine([bool]$Pass,[string]$Label) {
    if (!$Pass) { throw "C12 evidence mismatch suite=$Suite map=$Id $Label" }
    $script:Checks++
}
function Read-FrontierChannel([string]$Text,[string]$Record,[string]$Columns) {
    foreach ($Entry in [regex]::Matches($Text,("(?m)FRONTIER_C12 "+$Record+" ([^\r\n]+)"))) {
        $Values=[ordered]@{}
        foreach ($Field in [regex]::Matches($Entry.Groups[1].Value,'([a-z0-9_]+)=(-?\d+(?:\.\d+)?)')) {
            $Values.Add($Field.Groups[1].Value,[double]::Parse($Field.Groups[2].Value,$Culture))
        }
        foreach ($Name in $Columns.Split(' ')) {
            if (!$Values.Contains($Name)) { throw "Missing $Name for $Record in $Suite" }
        }
        [pscustomobject]$Values
    }
}
function Measure-FrontierColumn([object[]]$Data,[string]$Name,[switch]$Peak) {
    $Value=$Data | Measure-Object -Property $Name -Sum -Maximum
    if ($Peak) { return $Value.Maximum }
    return $Value.Sum
}
function Show-FrontierRates([object[]]$Data) {
    $Total=[math]::Max(1,(Measure-FrontierColumn $Data 'elapsed_ms'))
    [math]::Round(1000*((Measure-FrontierColumn $Data 'tx')+(Measure-FrontierColumn $Data 'rx'))/1024/$Total,2)
}

# In addition to packet metrics, independently verify all C11 outcome records,
# item grants, CRCs, roster, class bindings, deaths, and terminal completion.
& (Join-Path $PSScriptRoot 'TestC11Results.ps1') -Suites $Suites
foreach ($Suite in $Suites) {
    $Folder=Join-Path $Root "Saved\$Suite"
    $Proofs=Import-Csv -LiteralPath (Join-Path $Folder 'proofs.csv')
    $Ids=@($Proofs.Map | ForEach-Object {[int]$_} | Sort-Object -Unique)
    $Files=@(Get-ChildItem -LiteralPath $Folder -Filter '*.log' -File | Sort-Object Name)
    $Text=($Files | ForEach-Object {[IO.File]::ReadAllText($_.FullName)}) -join [Environment]::NewLine
    $Live=@(Read-FrontierChannel $Text 'LIVE' 'map party seat rtt loss jitter injected elapsed_ms offered lost flushed queued peak stale tx rx mobile restored quiet returns crc wrong normal discontinuities corrections over100 e95_cm max_cm acks ack95_ms ram_kib rise_kib issues')
    $Replay=@(Read-FrontierChannel $Text 'REPLAY' 'map party rtt loss jitter offered lost stale accepted retried age95_ms drift95_cm reached')
    $Resumes=@(Read-FrontierChannel $Text 'RESUME' 'map party event outage_ms acquire_ms total_ms')
    $Id=0
    Assert-FrontierLine ($Live.Count -eq $Proofs.Count -and $Replay.Count -eq 12*$Ids.Count) 'expected process and replay counts'
    Assert-FrontierLine ($Resumes.Count -eq 2*@($Live | Where-Object {$_.seat -eq -1 -and $_.injected}).Count) 'expected resume count'
    Assert-FrontierLine ($Text -notmatch 'Fatal error:|Ensure condition failed|Assertion failed|TravelFailure|FRONTIER_\w+ FAIL(?:ED)?\b') 'runtime error'
    foreach ($Id in $Ids) {
        Assert-FrontierLine ($Id -in $AllMaps) 'retired or missing map'
        $Set=@($Live | Where-Object {$_.map -eq $Id})
        $Servers=@($Set | Where-Object {$_.seat -eq -1})
        $Clients=@($Set | Where-Object {$_.seat -ge 0})
        $Swaps=@($Resumes | Where-Object {$_.map -eq $Id})
        $Cases=@($Replay | Where-Object {$_.map -eq $Id})
        Assert-FrontierLine ($Servers.Count -eq 1) 'server count'
        $S=$Servers[0]
        $Size=[int]$S.party
        Assert-FrontierLine ($Size -in 2,3 -and $Clients.Count -eq $Size -and ($Clients.seat | Sort-Object) -join ',' -eq (0..($Size-1) -join ',')) 'seats'
        Assert-FrontierLine ($S.rtt -in 0,60,120,200 -and $S.loss -in 0,1,5 -and $S.jitter -le ($S.rtt/2)) 'base channel'
        Assert-FrontierLine ($S.crc -ge 10*$Size) 'snapshot echoes'
        Assert-FrontierLine ($S.injected -in 0,1 -and $S.jitter -ge 0 -and $S.jitter -le 50) 'invalid channel'
        Assert-FrontierLine (@($Proofs | Where-Object { [int]$_.Map -eq $Id }).Count -eq $Size+1) 'missing outcome per process'
        if ($Text -match 'FRONTIER_C12 TERMINAL') {
            $Terminals=[regex]::Matches($Text,("FRONTIER_C12 TERMINAL map="+$Id+" stage=([123]) dx_cm=(-?\d+) dy_cm=(-?\d+)"))
            Assert-FrontierLine ($Terminals.Count -eq 3 -and (($Terminals | ForEach-Object {$_.Groups[1].Value}) -join ',') -eq '1,2,3') 'terminal access and chronology'
            foreach ($Terminal in $Terminals) {
                $Dx=[int]$Terminal.Groups[2].Value
                $Dy=[int]$Terminal.Groups[3].Value
                Assert-FrontierLine (($Dx*$Dx+$Dy*$Dy) -le 266*266) 'terminal offset'
            }
        }
        foreach ($Item in $Set) {
            Assert-FrontierLine ($Item.party -eq $Size -and $Item.rtt -eq $S.rtt -and $Item.loss -eq $S.loss -and $Item.jitter -eq $S.jitter -and $Item.injected -eq $S.injected) 'profile consistency'
            Assert-FrontierLine ($Item.elapsed_ms -gt 0 -and $Item.issues -eq 0 -and $Item.wrong -eq 0 -and $Item.tx -gt 0 -and $Item.rx -gt 0) 'traffic and CRC coherence'
            Assert-FrontierLine ($Item.ram_kib -gt 0 -and $Item.rise_kib -ge 0 -and $Item.rise_kib -le $Item.ram_kib) 'memory samples'
            Assert-FrontierLine ($Item.offered -gt $Item.lost+$Item.flushed+$Item.queued -and $Item.peak -le 256 -and $Item.queued -le $Item.peak) 'queue or packet count'
            if ($Item.seat -ge 0) {
                Assert-FrontierLine ($Item.normal -ge 10 -and $Item.acks -ge 10 -and $Item.ack95_ms -lt 30000) 'position and ack samples'
                Assert-FrontierLine ($Item.normal -ge $Item.corrections -and $Item.corrections -ge $Item.over100 -and $Item.e95_cm -le $Item.max_cm) 'corrections'
            }
        }
        if ($S.injected) {
            $Moved=@($Clients | Where-Object {$_.seat -eq 1})[0]
            Assert-FrontierLine ($S.restored -eq 2 -and $S.quiet -eq 2 -and $S.mobile -gt 0 -and $Moved.returns -eq 2 -and $Moved.mobile -gt 0) 'idle pilot, rebind, LTE traffic'
            Assert-FrontierLine ($Swaps.Count -eq 2 -and ($Swaps.event | Sort-Object) -join ',' -eq '1,2') 'handover then suspend'
            foreach ($Swap in $Swaps) {
                $Min=if ($Swap.event -eq 1) {900} else {1550}
                Assert-FrontierLine ($Swap.party -eq $Size -and $Swap.outage_ms -ge $Min -and $Swap.acquire_ms -ge 0 -and
                    [math]::Abs($Swap.total_ms-$Swap.outage_ms-$Swap.acquire_ms) -le 1 -and $Swap.total_ms -lt 30000) 'resume clock'
            }
        } else {
            Assert-FrontierLine (!$S.restored -and !$Swaps.Count -and !$S.mobile) 'steady profile'
        }
        $ClientTx=Measure-FrontierColumn $Clients 'tx'
        $ClientRx=Measure-FrontierColumn $Clients 'rx'
        Assert-FrontierLine ($ClientRx -le $S.tx -and $ClientTx -ge $S.rx) 'inconsistent wire byte counts'
        Assert-FrontierLine ($Cases.Count -eq 12 -and @($Cases | Group-Object rtt,loss).Count -eq 12) 'replay grid'
        foreach ($Case in $Cases) {
            Assert-FrontierLine ($Case.rtt -in 0,60,120,200 -and $Case.loss -in 0,1,5 -and $Case.party -eq $Size) 'replay axes'
            Assert-FrontierLine ($Case.reached -eq $Size -and $Case.accepted -ge 10 -and $Case.offered -eq $Case.lost+$Case.stale+$Case.accepted) 'replay convergence'
            Assert-FrontierLine (($Case.loss -or !$Case.lost) -and $Case.jitter -eq 25*[int]($Case.rtt -gt 0) -and
                [math]::Abs($Case.age95_ms-$Case.rtt/2) -le $Case.jitter+.01) 'replay delay and loss bounds'
            $Profiles.Add($Case)
        }
        $Resume1=($Swaps | Where-Object {$_.event -eq 1}).acquire_ms
        $Resume2=($Swaps | Where-Object {$_.event -eq 2}).acquire_ms
        $Rows.Add([pscustomobject]@{
            map=$Id; party=$Size; rtt=$S.rtt; loss=$S.loss; jitter=$S.jitter; injected=$S.injected
            offered=Measure-FrontierColumn $Set 'offered'; lost=Measure-FrontierColumn $Set 'lost'; discarded=Measure-FrontierColumn $Set 'flushed'
            stale=Measure-FrontierColumn $Set 'stale'; crc=$S.crc; wrong=$S.wrong
            samples=Measure-FrontierColumn $Clients 'normal'; corrected=Measure-FrontierColumn $Clients 'corrections'; over1m=Measure-FrontierColumn $Clients 'over100'
            worst_p95_cm=Measure-FrontierColumn $Clients 'e95_cm' -Peak; max_cm=Measure-FrontierColumn $Clients 'max_cm' -Peak
            worst_ack95_ms=Measure-FrontierColumn $Clients 'ack95_ms' -Peak
            client_KiBs=Show-FrontierRates $Clients; server_KiBs=Show-FrontierRates $Servers
            lte_ms=$Resume1; wake_ms=$Resume2
            process_peak_MiB=[math]::Round((Measure-FrontierColumn $Set 'ram_kib' -Peak)/1024,2)
            process_rise_MiB=[math]::Round((Measure-FrontierColumn $Set 'rise_kib' -Peak)/1024,2)
        })
    }
    foreach ($Entry in @($Live)) { $Network.Add($Entry) }
    $Live | Export-Csv -LiteralPath (Join-Path $Folder 'channels.csv') @CsvOptions
    $Replay | Export-Csv -LiteralPath (Join-Path $Folder 'replay.csv') @CsvOptions
    $Resumes | Export-Csv -LiteralPath (Join-Path $Folder 'resume.csv') @CsvOptions
}
if ($RequireCoverage) {
    foreach ($Size in 2,3) {
        $Selection=@($Rows | Where-Object {$_.party -eq $Size -and $_.injected})
        $Ready=@($Selection.map | Sort-Object -Unique)
        Assert-FrontierLine (($Ready -join ',') -eq ($AllMaps -join ',')) "missing C12 maps x$Size"
        Assert-FrontierLine (@($Selection | Group-Object rtt,loss).Count -eq 12) "missing C12 live base profile x$Size"
    }
}
$Summary=Join-Path $Root "Saved\$($Suites[0])\network-summary.csv"
$Rows | Sort-Object map,party | Export-Csv -LiteralPath $Summary @CsvOptions
$Echo=Measure-FrontierColumn $Rows 'crc'
$Wrong=Measure-FrontierColumn $Rows 'wrong'
$Reconnects=Measure-FrontierColumn $Network 'returns'
"C12 AUDIT PASS checks=$Checks missions=$($Rows.Count) processes=$($Network.Count) passive=$($Profiles.Count) compared=$Echo wrong=$Wrong resumes=$Reconnects"
