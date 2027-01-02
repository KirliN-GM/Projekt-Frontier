# The Windows launcher and the Android cook share one package manifest and bake.
[CmdletBinding()]
param([string]$UnrealRoot="$env:USERPROFILE\Epic Games\UE_5.9", [switch]$VerifyOnly, [switch]$ListPackages)
$ErrorActionPreference='Stop'
$operation=if ($ListPackages) { '-list' } elseif ($VerifyOnly) { '-verify' } else { '-make' }
& "$PSScriptRoot\BuildRelief.cmd" $operation $UnrealRoot
if ($LASTEXITCODE -ne 0) { throw "Frontier material preparation failed. Check Saved\Relief and the compiled FrontierEditor module." }
