# Creates an expendable, content-only map preview under Saved. Use -PrepareOnly
# for a commandlet run. Running without the switch opens the preview in UE.
[CmdletBinding()]
param(
    [string] $UnrealRoot = "$env:USERPROFILE\Epic Games\UE_5.9",
    [switch] $PrepareOnly
)
$ErrorActionPreference = 'Stop'
$root = Split-Path -Parent $PSScriptRoot
$preview = Join-Path $root 'Saved\Preview'
$project = Join-Path $preview 'ArsenalPreview.uproject'
$editor = Join-Path $UnrealRoot 'Engine\Binaries\Win64\UnrealEditor.exe'
if (!$PrepareOnly -and !(Test-Path -LiteralPath $editor -PathType Leaf)) {
    throw 'Set -UnrealRoot to your UE_5.9 installation directory.'
}

# Preserve the editor scripting plugins so VerifyMap.py can inspect the preview.
$descriptor = Get-Content -LiteralPath (Join-Path $root 'Frontier.uproject') -Raw -Encoding UTF8 | ConvertFrom-Json
$descriptor.PSObject.Properties.Remove('Modules')
$descriptor.Description = 'Red Arsenal temporary map preview'
$config = Get-Content -LiteralPath (Join-Path $root 'Config\DefaultEngine.ini') -Encoding UTF8 |
    Where-Object { $_ -notmatch '^\s*GlobalDefaultGameMode\s*=' }

# Only the map, its materials and the verification data belong in the preview.
$surfaces = 'Content\Frontier\Surfaces'
$materials = @(Get-ChildItem -LiteralPath (Join-Path $root $surfaces) -Filter '*.uasset' -File)
if (!$materials.Count) { throw 'No generated Arsenal materials found.' }
$files = @('Content\Maps\RedArsenal.umap', 'Content\FrontierData\Arsenal.json', 'Config\DefaultInput.ini')
foreach ($material in $materials) {
    $files += Join-Path $surfaces $material.Name
}
foreach ($file in $files) {
    if (!(Test-Path -LiteralPath (Join-Path $root $file) -PathType Leaf)) {
        throw "Missing Arsenal asset: $file"
    }
}

foreach ($folder in 'Config', 'Content\Maps', 'Content\FrontierData', $surfaces) {
    [void][System.IO.Directory]::CreateDirectory((Join-Path $preview $folder))
}
foreach ($file in $files) {
    Copy-Item -LiteralPath (Join-Path $root $file) -Destination (Join-Path $preview $file) -Force
}
$utf8 = [System.Text.UTF8Encoding]::new($false)
[System.IO.File]::WriteAllLines((Join-Path $preview 'Config\DefaultEngine.ini'), [string[]]$config, $utf8)
[System.IO.File]::WriteAllText($project, ($descriptor | ConvertTo-Json -Depth 20), $utf8)
Write-Output $project
if (!$PrepareOnly) {
    Start-Process -FilePath $editor -ArgumentList ('"{0}"' -f $project) -WorkingDirectory $preview -WindowStyle Normal
}
