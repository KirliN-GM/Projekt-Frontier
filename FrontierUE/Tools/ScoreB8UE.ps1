#Requires -Version 7.0
param([Parameter(Mandatory)][string]$Root,[string]$Prefix='run')
$ErrorActionPreference='Stop'
# Same strict CSV validation as the previous packaged baseline. Only the runner differs.
. "$PSScriptRoot\FrontierB8Metrics.ps1"
$score=[Collections.Generic.List[object]]::new()
function Check-Budget([string]$Case,[bool]$Pass,$Value){
    $score.Add([pscustomobject]@{Case=$Case;Pass=$Pass;Value=$Value})
}
function Get-Evidence([string]$tag){
    $d=Join-Path $Root "$Prefix$tag"
    $log=Get-Content -LiteralPath "$d\test.log" -Raw
    # Automation asks the engine to exit immediately with an explicit status.
    # Preview runs use the normal shutdown sequence.
    $clean=if($tag -eq 'auto'){$log -match 'RequestExitWithStatus\(1, 0,'}else{$log -match 'Log file closed'}
    if(!(Test-Path "$d\peak.txt") -or !$clean){throw "Incomplete UE run $d"}
    if($log -match 'FRONTIER_.*? FAIL\b|Log\w+: Error:|Fatal error|Ensure condition failed|Failed to compile Material|Failed to find shader'){throw "UE failure $d"}
    return $log
}
$maps=Get-Evidence maps
foreach($m in (@(1..15)+@(17..21))){
    if($maps -notmatch "FRONTIER_RUINS map=$m "){throw "Missing damage set $m"}
    foreach($v in 0..2){
        $samples=[regex]::Matches($maps,"FRONTIER_SWEEP map=$m view=$v n=100 p95=([\d.]+)")
        if($samples.Count -ne 1){throw "Missing map / view $m $v"}
        $ms=[double]$samples[0].Groups[1].Value
        Check-Budget "map-$m-view-$v" ($ms -gt 0 -and $ms -le 1000/30) $ms
    }
}
$base=Get-Evidence base
if($base -notmatch 'FRONTIER_ARES PASS upgrades=120'){throw 'Incomplete restoration'}
foreach($i in 11,24,86){
    if($base -notmatch "FRONTIER_BASEPERF phase=$i n=100 p95=([\d.]+)"){throw "Missing base $i"}
    $ms=[double]$Matches[1]
    Check-Budget "base-$i" ($ms -gt 0 -and $ms -le 1000/30) $ms
}
$all=foreach($Map in 6,15,21){
    $log=Get-Evidence "stress$Map"
    if($log -notmatch "FRONTIER_B8 begin map=$Map count=24 baseline=0" -or $log -notmatch 'FRONTIER_B8 PASS kits=4'){throw "Partial run $Map"}
    $dir="$Root\$($Prefix)stress$Map"
    $file=@(Get-ChildItem "$dir\Saved\Profiling\CSV" -Filter *.csv)
    if($file.Count -ne 1){throw "Invalid CSV count for $Map"}
    $r=Read-B8Stats $file[0].FullName ([long](Get-Content "$dir\peak.txt")) 30 1 $Prefix
    foreach($row in $r){
        Check-Budget "stress-$Map-$($row.Scene)" ($row.FrameP95 -le 1000/30) $row.FrameP95
    }
    if($log -notmatch 'FRONTIER_BOSS tris=(\d+) visible=([\d.]+)'){throw "Missing detail $Map"}
    Check-Budget "boss-$Map" ([int]$Matches[1] -ge 120000 -and [double]$Matches[2] -ge 2) $Matches[2]
    $mirrors=[regex]::Matches($log,'FRONTIER_KIT_MIRROR revision=\d+ ok=1 total_ms=([\d.]+)')
    if($mirrors.Count -ne 4 -or $log -match 'deferred to recovery'){throw "Incomplete mirror $Map"}
    Check-Budget "save-$Map" ($r[2].SaveMax -le 1000/30) $r[2].SaveMax
    $bytes=[math]::Max($r[1].UploadMean,$r[2].UploadMean)
    Check-Budget "pose-KiB-$Map" ($bytes -le 3072) $bytes
    Check-Budget "peak-MiB-$Map" ($r[0].PeakMiB -gt 0 -and $r[0].PeakMiB -le 3072) $r[0].PeakMiB
    $cpu=($r|Measure-Object -Property SkinP95 -Maximum).Maximum
    Check-Budget "pose-p95-$Map" ($cpu -le 10) $cpu
    $draw=($r|Measure-Object -Property DrawsP95 -Maximum).Maximum
    Check-Budget "draws-p95-$Map" ($draw -le 500) $draw
    $r
}
$auto=Get-Evidence auto
if($auto -notmatch 'Found (\d+) automation tests'){throw 'Suite missing'}
$total=[int]$Matches[1]
if($total -lt 56 -or [regex]::Matches($auto,'Test Completed. Result=\{Success\}').Count -ne $total){throw 'Automation failure'}
foreach($name in 'EnemyBudget','Reconstruction','Settlement','B7'){
    if($auto -notmatch "Result=\{Success\}.*Frontier.Data.$name\}"){throw "Test missing $name"}
    Check-Budget $name $true 'Success'
}
if($score.Count -ne 100){throw "Unexpected checks $($score.Count)"}
$score | Export-Csv "$Root\$($Prefix)Score.csv" -NoTypeInformation
$all | Export-Csv "$Root\$($Prefix)Combat.csv" -NoTypeInformation
$score|Where-Object {!$_.Pass}
"UE B8 $(@($score|Where-Object Pass).Count)/100"
