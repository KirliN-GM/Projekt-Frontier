# UE Editor with one isolated profile per case. -Package supports older development fixtures.
# .\Tools\CheckArchitecture.ps1 -Maps 1,4,6,15 -Size 3 -MobilePreview
# .\Tools\CheckArchitecture.ps1 -Maps ((1..15)+(17..21)) -OnlyHeadless
[CmdletBinding()]
param(
    [string]$Package,
    [string]$Output,
    [ValidateNotNullOrEmpty()][ValidateRange(1,21)][ValidateScript({$_ -ne 16})][int[]]$Maps=@(1,4,6,15),
    [ValidateNotNullOrEmpty()][ValidateRange(1,3)][int[]]$Size=@(3),
    [ValidateRange(0,5)][int]$ForcePilot=1,
    [ValidateRange(-1,8)][int]$CampaignKit=8,
    [switch]$OnlyHeadless,
    [switch]$MobilePreview
)
$ErrorActionPreference='Stop'
$root=Split-Path -Parent $PSScriptRoot
if (!$Output) {$Output=Join-Path $root 'Saved\WindowsQA\Architecture'}
$runner=Join-Path $PSScriptRoot 'CheckCoop.ps1'
$opts=@{Package=$Package;MobilePreview=$MobilePreview}
& $runner @opts -Commands -Output (Join-Path $Output 'Fixtures')
& $runner @opts -Props -Maps $Maps -Headless -ForcePilot $ForcePilot -Output (Join-Path $Output 'Fixtures')

# The trace covers every active input frame. Flight, settlement, stage
# order and duplicate checks are independently asserted by CheckCoop.
function Read-FrontierTrace {
    param([string]$Case,[string]$Mode)
    $log=Join-Path $Output "$Mode\$Case\Test.log"
    $body=[IO.File]::ReadAllText($log)
    $traces=[regex]::Matches($body,'FRONTIER_TRACE map=\d+ frames=\d+ shots=\d+ state=[0-9a-f]{8}')
    $ends=[regex]::Matches($body,'FRONTIER_ROUTE PASS [^\r\n]+')
    if ($traces.Count -ne 1 -or $ends.Count -ne 1) {throw "Missing or duplicate mission trace in $log"}
    if ($Mode -eq 'Local' -and ([regex]::Matches($body,'FRONTIER_FLIGHT END [^\r\n]*view=1').Count -ne 2 -or
        $body.Contains('FRONTIER_HEADLESS'))) {throw "Local view inactive in $log"}
    $kit=[regex]::Matches($body,'FRONTIER_TRIAL_BUILD [^\r\n]+')
    if ($CampaignKit -ge 0 -and $kit.Count -ne 1) {throw "Missing loadout in $log"}
    $score=[regex]::Matches($body,'FRONTIER_(?:MVP|CONTRIBUTION) [^\r\n]+') | ForEach-Object {$_.Value}
    return ($kit.Value -join ' ')+' '+$traces[0].Value+' '+$ends[0].Value+' '+($score -join ' ')
}

foreach ($count in $Size) {
    foreach ($map in $Maps) {
        $route=@{Route=$true;CampaignKit=$CampaignKit;Size=$count;Maps=$map;ForcePilot=$ForcePilot}
        $case="Route-$count-$map-$ForcePilot"
        & $runner @opts @route -Headless -Replay -Output (Join-Path $Output 'Replay')
        $test=Read-FrontierTrace $case 'Replay'
        if ($OnlyHeadless) {continue}
        & $runner @opts @route -Output (Join-Path $Output 'Local')
        $control=Read-FrontierTrace $case 'Local'
        if ($control -cne $test) {throw "Simulation divergence on $case. Local $control. Replay $test"}
        Write-Output "PARITY PASS $case $test"
    }
}
