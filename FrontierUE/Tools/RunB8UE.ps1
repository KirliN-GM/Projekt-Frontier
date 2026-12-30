#Requires -Version 7.0
# Runs editor-only mobile preview, not a packaged Windows game. Use a fresh
# output root each time. Do not mix hardware runs, or rerun only failed samples.
param([string]$Engine="$env:USERPROFILE\Epic Games\UE_5.9\Engine",
      [string]$Root,[ValidatePattern('^[a-zA-Z0-9_-]+$')][string]$Prefix='run')
$ErrorActionPreference='Stop'
$u=Split-Path -Parent $PSScriptRoot
$project=Join-Path $u 'Frontier.uproject'
$editor=Join-Path $Engine 'Binaries\Win64\UnrealEditor-Cmd.exe'
if(!$Root){$Root=Join-Path $u ('Saved\WindowsQA\B8-'+(Get-Date -Format yyyyMMdd-HHmmss))}
$job=[IO.Directory]::CreateDirectory($Root).FullName
. "$PSScriptRoot\FrontierPreview.ps1"
function Invoke-Stress([string]$key,[int]$mission,[int]$rate){Invoke-FrontierPreview $key ('/Game/Maps/RedArsenal?Pilot=1?Mission='+$mission+'?Launch -FrontierVerify -FrontierFlightTest -FrontierProfile -FrontierPerfQA -FrontierKitTrial=0 -benchmark -ExecCmds="csvprofile frames='+($rate*31)+'"') 34 $rate 1280 720}
function Invoke-Maps12($id){Invoke-FrontierPreview $id '/Game/Maps/MapOne?Pilot=1?Mission=1?Launch -FrontierVerify -FrontierSweep12 -benchmark' 1200 30 1280 720}
function Invoke-Base12($id){Invoke-FrontierPreview $id '/Game/Maps/RedArsenal -FrontierMenuTest -DeckFlow -FrontierAresQA -FrontierBasePerf12 -benchmark' 45 30 1280 720}
function Invoke-Auto12($id){Invoke-FrontierPreview $id '/Game/Maps/RedArsenal -FrontierMenuTest -NullRHI -ExecCmds="Automation RunTests Frontier.Data+Frontier.Audio;Quit" -TestExit="Automation Test Queue Empty"' 250 30 1280 720}
function Invoke-Study12($id){Invoke-FrontierPreview $id '/Game/Maps/RedArsenal?Pilot=1?Mission=2?Launch -FrontierVerify -FrontierRuinStudy -benchmark' 30 30 1280 720}
Invoke-Stress "$($Prefix)stress15" 15 30
Invoke-Base12 "$($Prefix)base"
Invoke-Auto12 "$($Prefix)auto"
Invoke-Maps12 "$($Prefix)maps"
Invoke-Stress "$($Prefix)stress6" 6 30
Invoke-Stress "$($Prefix)stress21" 21 30
Invoke-Stress "$($Prefix)hz60" 21 60
Invoke-Study12 "$($Prefix)study"
& "$PSScriptRoot\ScoreB8UE.ps1" -Root $Root -Prefix $Prefix
