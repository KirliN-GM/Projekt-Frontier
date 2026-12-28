#requires -Version 7.0
# Passive, explicitly selected local Android session. No install, start, input, logcat or reset.
[CmdletBinding()]
param(
    [switch]$SelfTest,
    [string]$Serial,
    [switch]$ConfirmLocalCapture,
    [string]$Sdk,
    [ValidateRange(1,60)][int]$Minutes=20
)
$ErrorActionPreference='Stop'
Set-StrictMode -Version Latest
$package='com.kirlingm.frontier'

function Read-B8Battery([string]$Text,[string]$Current) {
    $result=[ordered]@{TemperatureC=$null; LevelPct=$null; CurrentMicroA=$null; Powered=$null}
    if ($Text -notmatch '(?im)^\s*present:\s*true\s*$' -or
        $Text -match '(?i)updates stopped|updates paused') { return [pscustomobject]$result }
    if ($Text -match '(?im)^\s*temperature:\s*(-?\d{1,4})\s*$') {
        $temperature=[int]$Matches[1]
        if ($temperature -ge -500 -and $temperature -le 1000) { $result.TemperatureC=$temperature/10.0 }
    }
    if ($Text -match '(?im)^\s*scale:\s*(\d{1,6})\s*$') {
        $scale=[int]$Matches[1]
        if ($scale -gt 0 -and $Text -match '(?im)^\s*level:\s*(\d{1,6})\s*$') {
            $level=[int]$Matches[1]
            if ($level -le $scale) { $result.LevelPct=[math]::Round(100.0*$level/$scale,3) }
        }
    }
    if ($Current.Trim() -match '^-?\d{1,8}$' -and [math]::Abs([long]$Current) -le 30000000) {
        $result.CurrentMicroA=[long]$Current
    }
    if ($Text -match '(?im)^\s*(AC|USB|Wireless|Dock) powered:\s*true\s*$') { $result.Powered=$true }
    elseif ($Text -match '(?im)^\s*AC powered:\s*false\s*$' -and
            $Text -match '(?im)^\s*USB powered:\s*false\s*$' -and
            $Text -match '(?im)^\s*Wireless powered:\s*false\s*$' -and
            $Text -match '(?im)^\s*status:\s*3\s*$') { $result.Powered=$false }
    return [pscustomobject]$result
}

function Read-B8Memory([string]$Text,[string]$ProcessId) {
    $result=[ordered]@{PssKiB=$null; RssKiB=$null}
    if ($Text -notmatch ('(?im)MEMINFO in pid '+[regex]::Escape($ProcessId)+' \['+[regex]::Escape($package)+'\]')) {
        return [pscustomobject]$result
    }
    if ($Text -match '(?i)\bTOTAL PSS:\s*(\d{1,10})\b') { $result.PssKiB=[long]$Matches[1] }
    elseif ($Text -match '(?im)^\s*TOTAL\s+(\d{1,10})\s+\d+') { $result.PssKiB=[long]$Matches[1] }
    if ($Text -match '(?i)\bTOTAL RSS:\s*(\d{1,10})\b') { $result.RssKiB=[long]$Matches[1] }
    return [pscustomobject]$result
}

function Find-B8Surface([string]$Text) {
    # One game SurfaceView only. Never use a whole-display latency sample or a guessed layer.
    $safe=@($Text -split '\r?\n' | ForEach-Object { $_.Trim() } | Where-Object {
        $_ -cmatch '^SurfaceView[ A-Za-z0-9_./()#:\[\]-]{1,384}$' -and
        $_ -cmatch ('(?<![A-Za-z0-9_.])'+[regex]::Escape($package)+'(?=/|[ \]\)#]|$)') -and
        $_ -notmatch 'Background|Dim Layer|InputSink'
    })
    if ($safe.Count -gt 1) { $safe=@($safe | Where-Object { $_ -cmatch 'BLAST' }) }
    if ($safe.Count -eq 1) { return $safe[0] }
}

function New-B8Frames {
    return @{Last=0L; Samples=[Collections.Generic.List[double]]::new(); Baselines=0; Gaps=0; Stale=0; Missing=0}
}

function Update-B8Frames($State,[string]$Text) {
    # FrameTracker columns are desiredPresent, actualPresent and frameReady in ns.
    # Ignore the period header, unpresented frames and incomplete fences.
    $times=[Collections.Generic.List[long]]::new()
    foreach ($row in $Text -split '\r?\n') {
        if ($row -notmatch '^\s*-?\d+\s+(\d{1,19})\s+-?\d+\s*$') { continue }
        $stamp=0L
        if (![long]::TryParse($Matches[1],[ref]$stamp) -or $stamp -le 0 -or $stamp -eq [long]::MaxValue) { continue }
        if ($times.Count -and $times[-1] -eq $stamp) { continue }
        if ($times.Count -and $times[-1] -gt $stamp) { $times.Clear(); break }
        $times.Add($stamp)
    }
    if (!$times.Count) { $State.Missing++; $State.Last=0L; return 'Unavailable' }
    if (!$State.Last) { $State.Last=$times[-1]; $State.Baselines++; return 'Baseline' }
    if ($times[-1] -le $State.Last) { $State.Stale++; return 'Stale' }
    $begin=$times.IndexOf($State.Last)
    if ($begin -lt 0) {
        # A non-overlapping ring may have wrapped. Do not invent a long frame or double-count history.
        $State.Gaps++
        $State.Last=$times[-1]
        return 'Gap'
    }
    for ($i=$begin+1; $i -lt $times.Count; $i++) {
        $State.Samples.Add(($times[$i]-$times[$i-1])/1000000.0)
    }
    $State.Last=$times[-1]
    return 'Fresh'
}

function Get-B8Summary($Frames,$Rows,[double]$Seconds,[string]$Status) {
    $sorted=$Frames.Samples.ToArray()
    [array]::Sort($sorted)
    $sum=0.0
    foreach ($value in $sorted) { $sum+=$value }
    $summary=[ordered]@{
        Status=$Status; ElapsedSeconds=[math]::Round($Seconds,2); Samples=$Rows.Count
        Intervals=$sorted.Count; ObservedSeconds=[math]::Round($sum/1000,3)
        Baselines=$Frames.Baselines; StalePolls=$Frames.Stale; MissingPolls=$Frames.Missing; Gaps=$Frames.Gaps
        SampledFps=$null; PresentP95ms=$null; PresentP99ms=$null; CpuMs=$null; GpuMs=$null
        PeakPssKiB=$null; PeakRssKiB=$null; PeakBatteryC=$null; BatteryDropPoints=$null
        StartBatteryC=$null; EndBatteryC=$null; StartLevelPct=$null; EndLevelPct=$null
    }
    if ($sorted.Count -ge 100) {
        $summary.SampledFps=[math]::Round(1000*$sorted.Count/$sum,2)
        $summary.PresentP95ms=[math]::Round($sorted[[int][math]::Ceiling(.95*$sorted.Count)-1],3)
        $summary.PresentP99ms=[math]::Round($sorted[[int][math]::Ceiling(.99*$sorted.Count)-1],3)
    }
    if ($Rows.Count) {
        $summary.StartBatteryC=$Rows[0].TemperatureC
        $summary.EndBatteryC=$Rows[-1].TemperatureC
        $summary.StartLevelPct=$Rows[0].LevelPct
        $summary.EndLevelPct=$Rows[-1].LevelPct
    }
    $unplugged=$Rows.Count -ge 2
    foreach ($row in $Rows) {
        if ($row.Powered -ne $false -or $null -eq $row.LevelPct) { $unplugged=$false }
        foreach ($field in 'PssKiB','RssKiB','TemperatureC') {
            $name=if ($field -eq 'TemperatureC') { 'PeakBatteryC' } else { 'Peak'+$field }
            if ($null -ne $row.$field -and ($null -eq $summary[$name] -or $row.$field -gt $summary[$name])) {
                $summary[$name]=$row.$field
            }
        }
    }
    if ($unplugged) { $summary.BatteryDropPoints=[math]::Round($Rows[0].LevelPct-$Rows[-1].LevelPct,3) }
    return [pscustomobject]$summary
}

function Test-B8Fixtures {
    function Assert-B8($Value,[string]$Reason) { if (!$Value) { throw "Fixture failed: $Reason" } }
    $text=@('present: true','USB powered: false','AC powered: false','Wireless powered: false',
        'status: 3','level: 172','scale: 200','temperature: 325') -join [Environment]::NewLine
    $battery=Read-B8Battery $text '-427000'
    Assert-B8 ($battery.LevelPct -eq 86 -and $battery.TemperatureC -eq 32.5 -and $battery.CurrentMicroA -eq -427000 -and $battery.Powered -eq $false) 'battery'
    $none=Read-B8Battery $text.Replace('scale: 200','scale: 0').Replace('temperature: 325','temperature: -800') 'Permission denied'
    Assert-B8 ($null -eq $none.LevelPct -and $null -eq $none.TemperatureC -and $null -eq $none.CurrentMicroA) 'no fabricated readings'
    Assert-B8 ($null -eq (Read-B8Battery ('UPDATES STOPPED'+[Environment]::NewLine+$text) '400').CurrentMicroA -and
               $null -eq (Read-B8Battery $text.Replace('level: 172','level: 202') '').LevelPct -and
               (Read-B8Battery $text.Replace('USB powered: false','USB powered: true') '').Powered -eq $true) 'battery source checks'
    $mem='** MEMINFO in pid 52 [com.kirlingm.frontier] ** TOTAL PSS: 153620 TOTAL RSS: 254882'
    $ok=Read-B8Memory $mem '52'
    Assert-B8 ($ok.PssKiB -eq 153620 -and $ok.RssKiB -eq 254882 -and $null -eq (Read-B8Memory $mem '51').PssKiB) 'private process'
    $layer='SurfaceView[com.kirlingm.frontier/com.epicgames.unreal.GameActivity](BLAST)#84'
    Assert-B8 ((Find-B8Surface $layer) -eq $layer -and !(Find-B8Surface ($layer+';')) -and
               !(Find-B8Surface $layer.Replace('frontier/','frontier.other/')) -and
               !(Find-B8Surface ($layer+[Environment]::NewLine+$layer+'2'))) 'unique app surface'
    $frames=New-B8Frames
    $lines=@('16666666','0 0 0','5 9223372036854775807 8','1 1000000000 12')
    Assert-B8 ((Update-B8Frames $frames ($lines -join [Environment]::NewLine)) -eq 'Baseline') 'initial buffer'
    foreach ($i in 1..100) { $lines+='4 '+(1000000000L+$i*20000000L)+' 5' }
    $packet=$lines -join [Environment]::NewLine
    Assert-B8 ((Update-B8Frames $frames $packet) -eq 'Fresh' -and $frames.Samples.Count -eq 100) 'actual present'
    Assert-B8 ((Update-B8Frames $frames $packet) -eq 'Stale' -and $frames.Samples.Count -eq 100) 'repeated buffer'
    Assert-B8 ((Update-B8Frames $frames '1 5000000000 1') -eq 'Gap') 'lost overlap'
    Assert-B8 ((Update-B8Frames $frames '') -eq 'Unavailable') 'no timestamps'
    $outOfOrder=@('1 900 12','1 900 12','1 750 12') -join [Environment]::NewLine
    Assert-B8 ((Update-B8Frames $frames $outOfOrder) -eq 'Unavailable' -and !$frames.Last) 'backwards timestamps'
    $rows=@([pscustomobject]@{PssKiB=100;RssKiB=555;Powered=$false;LevelPct=86;TemperatureC=32.5},
            [pscustomobject]@{PssKiB=150;RssKiB=$null;Powered=$false;LevelPct=84;TemperatureC=34.3})
    $check=Get-B8Summary $frames $rows 8 'Fixture'
    Assert-B8 ($check.PresentP95ms -eq 20 -and $check.PresentP99ms -eq 20 -and $check.SampledFps -eq 50 -and
               $check.PeakPssKiB -eq 150 -and $check.PeakRssKiB -eq 555 -and $check.BatteryDropPoints -eq 2 -and
               $check.StartBatteryC -eq 32.5 -and $check.EndBatteryC -eq 34.3) 'aggregation'
    $rank=New-B8Frames
    foreach ($n in 100..2) { $rank.Samples.Add($n) }
    Assert-B8 ($null -eq (Get-B8Summary $rank $rows 8 'Fixture').PresentP99ms) 'too few intervals'
    $rank.Samples.Add(1)
    $percentiles=Get-B8Summary $rank $rows 8 'Fixture'
    Assert-B8 ($percentiles.PresentP95ms -eq 95 -and $percentiles.PresentP99ms -eq 99) 'nearest ranks'
    $rows[1].Powered=$true
    $empty=Get-B8Summary (New-B8Frames) $rows 8 'Fixture'
    Assert-B8 ($null -eq $empty.SampledFps -and $null -eq $empty.BatteryDropPoints) 'missing and powered'
    'PASS B8 synthetic fixtures only. No device or ADB access.'
}

if ($SelfTest) { Test-B8Fixtures; return }
if (!$ConfirmLocalCapture -or $Serial -cnotmatch '\A[A-Za-z0-9][A-Za-z0-9_.-]{0,95}\z') {
    throw 'Capture is off. Specify an explicit local -Serial and -ConfirmLocalCapture, or use -SelfTest.'
}
if ($env:ADB_SERVER_SOCKET -or $env:ANDROID_ADB_SERVER_ADDRESS -or $env:ADB_TRACE -or $env:ADB_VENDOR_KEYS) {
    throw 'Custom ADB routing, tracing or keys are not supported.'
}
$androidQA=Join-Path (Split-Path -Parent $PSScriptRoot) 'Saved\AndroidQA'
if (!$Sdk) { $Sdk=if ($env:ANDROID_HOME) { $env:ANDROID_HOME } else { Join-Path $androidQA 'Sdk' } }
$adb=Join-Path $Sdk 'platform-tools\adb.exe'
if (!(Test-Path -LiteralPath $adb -PathType Leaf)) { throw 'Set -Sdk to a local Android SDK with platform-tools.' }

function Read-B8Local([string]$Query) {
    $start=[Diagnostics.ProcessStartInfo]::new()
    $start.FileName=$adb
    $start.UseShellExecute=$false
    $start.RedirectStandardOutput=$start.RedirectStandardError=$true
    $start.CreateNoWindow=$true
    foreach ($arg in '-H','127.0.0.1','-P','5037','-s',$Serial,'shell',$Query) { $start.ArgumentList.Add($arg) }
    $process=[Diagnostics.Process]::Start($start)
    try {
        $output=$process.StandardOutput.ReadToEndAsync()
        $errors=$process.StandardError.ReadToEndAsync()
        if (!$process.WaitForExit(6000)) { $process.Kill(); return '' }
        if ($process.ExitCode -ne 0) { return '' }
        return $output.GetAwaiter().GetResult().Trim()
    } finally { $process.Dispose() }
}

$main=Read-B8Local "pidof $package"
if ($main -notmatch '^\d{1,9}$') { throw 'Start Frontier in the foreground on the selected authorized device first.' }
$dir=Join-Path $androidQA ('B8-'+[guid]::NewGuid().ToString('N').Substring(0,12))
[void][IO.Directory]::CreateDirectory($dir)
$samples=Join-Path $dir 'samples.csv'
$rows=[Collections.Generic.List[object]]::new()
$frames=New-B8Frames
$clock=[Diagnostics.Stopwatch]::StartNew()
$end=$Minutes*60
$nextVitals=0
$nextLayer=0
$layer=$null
$status='Interrupted'
try {
    while ($true) {
        $startS=$clock.Elapsed.TotalSeconds
        if ($startS -ge $nextLayer) {
            if ((Read-B8Local "pidof $package") -cne $main) { $status='ProcessChangedOrLost'; break }
            $newLayer=Find-B8Surface (Read-B8Local "dumpsys SurfaceFlinger --list | grep -F '$package'")
            if ($newLayer -cne $layer) { $frames.Last=0L; $layer=$newLayer }
            $nextLayer=$startS+5
        }
        $latency=if ($layer) { Read-B8Local "dumpsys SurfaceFlinger --latency '$layer'" } else { '' }
        $frameState=Update-B8Frames $frames $latency
        if ($startS -ge $nextVitals -or $startS -ge $end) {
            if ((Read-B8Local "pidof $package") -cne $main) { $status='ProcessChangedOrLost'; break }
            $memory=Read-B8Memory (Read-B8Local "dumpsys meminfo -s $main") $main
            $battery=Read-B8Battery (Read-B8Local 'dumpsys battery') (Read-B8Local 'cat /sys/class/power_supply/battery/current_now')
            $row=[pscustomobject]@{Seconds=[math]::Round($startS,2);PssKiB=$memory.PssKiB;RssKiB=$memory.RssKiB
                TemperatureC=$battery.TemperatureC;LevelPct=$battery.LevelPct;CurrentMicroA=$battery.CurrentMicroA
                Powered=$battery.Powered;FrameState=$frameState;Intervals=$frames.Samples.Count}
            $rows.Add($row)
            $row | Export-Csv -LiteralPath $samples -NoTypeInformation -Append -Encoding utf8
            $nextVitals=$startS+10
        }
        if ($startS -ge $end) { $status='DurationReached'; break }
        $pause=[math]::Min($startS+0.75,$end)-$clock.Elapsed.TotalSeconds
        if ($pause -gt 0) { Start-Sleep -Milliseconds ([int][math]::Ceiling($pause*1000)) }
    }
} finally {
    $summary=Get-B8Summary $frames $rows $clock.Elapsed.TotalSeconds $status
    $summary | ConvertTo-Json | Set-Content -LiteralPath (Join-Path $dir 'summary.json') -Encoding utf8
    $summary
    Write-Output "Local capture folder: $dir"
}
if ($status -ne 'DurationReached') { throw 'Incomplete capture. Inspect the local summary.' }
