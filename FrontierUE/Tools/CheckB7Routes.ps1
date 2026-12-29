#Requires -Version 7.0
# Full solo campaign checks. Every process gets its own test profile and uses
# the real motor, equipped profile, finite medkit stock, combat and evacuation.
[CmdletBinding()]
param([string]$Package,[Parameter(Mandatory)][string]$Output,
    [ValidateRange(1,21)][ValidateScript({$_ -ne 16})][int[]]$Maps=(1..15)+(17..21),
    [ValidateRange(0,5)][int[]]$Pilots=@(4,5,2,0,1,3),
    [ValidateRange(1,6)][int]$Workers=4,[switch]$PressureQA)
$ErrorActionPreference='Stop'
if(!$Package){$Package=Join-Path (Split-Path -Parent $PSScriptRoot) 'Builds\Windows'}
if(!$Pilots.Count -or !$Maps.Count -or ($Pilots|Sort-Object -Unique).Count -ne $Pilots.Count -or
    ($Maps|Sort-Object -Unique).Count -ne $Maps.Count){throw 'Use unique pilots and maps.'}
$Package=(Resolve-Path -LiteralPath $Package).Path
$Output=$ExecutionContext.SessionState.Path.GetUnresolvedProviderPathFromPSPath($Output)
if(Test-Path -LiteralPath $Output){throw 'Use a new report directory.'}
[void][IO.Directory]::CreateDirectory($Output)
$check=Join-Path $PSScriptRoot 'CheckWindows.ps1'
$cases=foreach($id in $Maps){foreach($role in $Pilots){[pscustomobject]@{Map=$id;Role=$role}}}
$cases|ForEach-Object -ThrottleLimit $Workers -Parallel {
    $ErrorActionPreference='Stop'
    $id=$_.Map
    $role=$_.Role
    $d=Join-Path $using:Output "M$id-R$role"
    [void][IO.Directory]::CreateDirectory($d)
    try {
        $underPressure=[bool]$using:PressureQA
        & $using:check -Package $using:Package -Output $d -MobilePreview -Route -KitTrial 1 -ForcePilot $role -Maps $id -PressureQA:$underPressure *> "$d\check.txt"
        $raw=Get-Content -LiteralPath "$d\Route-$id.log" -Raw
        $matchesB7=[regex]::Matches($raw,'FRONTIER_B7_ROUTE ([^\r\n]+)')
        if($matchesB7.Count -ne 1){throw 'Missing unique route measurement'}
        $record=[ordered]@{}
        foreach($entry in $matchesB7[0].Groups[1].Value.Split(' ',[StringSplitOptions]::RemoveEmptyEntries)){
            $key,$value=$entry.Split('=')
            if($key -and $value){$record[$key]=[double]::Parse($value,[cultureinfo]::InvariantCulture)}
        }
        $build=[regex]::Match($raw,"FRONTIER_TRIAL_BUILD map=$id role=$role level=(\d+) weapon=(\S+)")
        $pass=[regex]::Match($raw,"FRONTIER_ROUTE PASS map=$id role=$role frame=(\d+) deaths=(\d+) sectors=(\d+) jobs=(\d+)")
        if(!$build.Success -or !$pass.Success -or $record.map -ne $id -or $record.role -ne $role -or
            [int]$pass.Groups[2].Value -ne $record.deaths -or $record.boss_deaths -gt $record.deaths -or
            $record.boss_s -le 0 -or $record.boss_damage -le 0 -or $record.boss_dps -le 0 -or
            $record.small -gt 4 -or $record.large -gt 1 -or $record.boss_kits -gt $record.small+$record.large -or
            ($record.small+$record.large -gt 0 -and $record.kit_hp -le 0)){
            throw "Inconsistent counters $($matchesB7[0].Value)"
        }
        $record.level=[int]$build.Groups[1].Value
        $record.pressure=$underPressure
        $record.pauses=[regex]::Matches($raw,'FRONTIER_PRESSURE pause frame=').Count
        if ($underPressure -ne ($record.pauses -gt 0)){throw 'Invalid targeting policy.'}
        $record.weapon=$build.Groups[2].Value
        $record.jobs=[int]$pass.Groups[4].Value
        $record.total_s=[math]::Round([int]$pass.Groups[1].Value/30,2)
        $record|ConvertTo-Json|Set-Content "$d\pass.json"
        "PASS M$id-R$role $($matchesB7[0].Value)"
    }catch{
        $_.Exception.Message|Set-Content "$d\failed.txt"
        "FAIL M$id-R$role $($_.Exception.Message)"
    }
}
$rows=@(Get-ChildItem "$Output\*\pass.json"|ForEach-Object {Get-Content -Raw -LiteralPath $_.FullName|ConvertFrom-Json}|Sort-Object map,role)
$rows|Export-Csv "$Output\Routes.csv"
if($rows.Count -ne $cases.Count){throw "$($rows.Count)/$($cases.Count) passed. Inspect failed.txt and individual logs."}
if(4 -in $Pilots -and $Maps.Count -ge 15 -and ($rows|Measure-Object -Property rushes -Sum).Sum -eq 0){throw 'Titan rush was not exercised.'}
"B7 PASS routes=$($rows.Count) maps=$($Maps.Count) roles=$($Pilots.Count)"
