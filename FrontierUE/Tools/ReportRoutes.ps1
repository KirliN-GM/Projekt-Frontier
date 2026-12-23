$ErrorActionPreference='Stop'
$root = Split-Path -Parent $PSScriptRoot
$module = Get-Item -LiteralPath "$root\Binaries\Win64\UnrealEditor-Frontier.dll"
$settings = Get-Content -Raw -Encoding utf8 -LiteralPath "$root\Content\FrontierData\Campaign.json" | ConvertFrom-Json
$report = foreach ($id in 1..16) {
    $file = Get-Item -LiteralPath "$root\Saved\Route-$id.log"
    $log = [IO.File]::ReadAllText($file.FullName)
    $map = $settings.maps[$id-1]
    $success = [regex]::Matches($log, "FRONTIER_ROUTE PASS map=$id role=(\d+) frame=(\d+) deaths=(\d+) sectors=(\d+) jobs=(\d+) deck=(\d+) distance_m=([0-9.]+) max_step_cm=([0-9.]+) plans=(\d+)")
    if ($file.LastWriteTimeUtc -lt $module.LastWriteTimeUtc) { throw "Map $id predates the current module" }
    $receipt = Get-Content -LiteralPath "$root\Saved\Route-$id.txt" -Tail 1
    if ($success.Count -ne 1 -or $receipt -ne "QA EXIT=0 $($success[0].Value)" -or
        $log -match '(?m)^Log\w+: Error: |Fatal error:|Ensure condition failed|TravelFailure|FRONTIER_TRAVERSE|-FrontierTraverse|FRONTIER_CREATURE missing') {
        throw "Map $id did not pass"
    }
    $g = $success[0].Groups
    $pilot = [int]$g[1].Value
    $arena = [regex]::Match($log, "FRONTIER_ROUTE arena map=$id frame=(\d+)")
    $deaths = [regex]::Matches($log, "FRONTIER_ROUTE respawn map=$id count=\d+ arena=[01]").Count
    $bossDeaths = [regex]::Matches($log, "FRONTIER_ROUTE respawn map=$id count=\d+ arena=1").Count
    $tasks = if($id -eq 1){2}else{$map.objectives.Count}
    if (!$arena.Success -or $deaths -ne [int]$g[3].Value -or [int]$g[4].Value -ne $map.sectors -or
        [int]$g[5].Value -ne $tasks -or ($id -eq 16 -and [int]$g[6].Value -ne 2) -or
        !$log.Contains("FRONTIER_FLIGHT END map=$id pickup=0 skipped=0") -or
        !$log.Contains("FRONTIER_FLIGHT END map=$id pickup=1 skipped=0") -or
        !$log.Contains("FRONTIER_PILOT map=$id class=$pilot ") -or
        !$log.Contains("FRONTIER_CREATURE rigs=42 frames=51")) {
        throw "Map $id is incomplete"
    }
    [pscustomobject][ordered]@{
        Mapa=$id
        Nazwa=$map.namePL
        Klasa=$settings.classes[$pilot].namePL
        Sektory=[int]$g[4].Value
        Cele=[int]$g[5].Value
        CeleNaKladkachMapy16=if($id -eq 16){[int]$g[6].Value}else{$null}
        ZgonyDoBramy=$deaths-$bossDeaths
        ZgonyNaArenie=$bossDeaths
        Odrodzenia=$deaths
        DystansM=$g[7].Value
        NajdluzszyKrokCm=$g[8].Value
        PlanyTrasy=[int]$g[9].Value
        KlatkaWejsciaNaArene=[int]$arena.Groups[1].Value
        KlatkaEwakuacji=[int]$g[2].Value
        Odlot='OK'
    }
}
$csvOptions = @{}
if ($PSVersionTable.PSVersion.Major -lt 6) { $csvOptions.NoTypeInformation = $true }
$report | Export-Csv @csvOptions -Encoding utf8 -LiteralPath "$root\Docs\Trasy-UE.csv"
$report | Format-Table Mapa,Nazwa,Klasa,Sektory,Cele,ZgonyDoBramy,ZgonyNaArenie,DystansM,NajdluzszyKrokCm
$total = ($report | Measure-Object -Property Odrodzenia -Sum).Sum
$before = ($report | Measure-Object -Property ZgonyDoBramy -Sum).Sum
$sectors = ($report | Measure-Object -Property Sektory -Sum).Sum
$jobs = ($report | Measure-Object -Property Cele -Sum).Sum
Write-Output "PASS $($report.Count) maps, $sectors sectors, $jobs objectives, $total deaths ($before before arena, $($total-$before) inside)"
