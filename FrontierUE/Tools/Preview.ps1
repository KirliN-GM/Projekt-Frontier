# Creates an expendable, content-only map preview under Saved. Use -PrepareOnly
# for a commandlet run. Running without the switch opens the preview in UE.
[CmdletBinding()]
param(
    [string] $UnrealRoot = "$env:USERPROFILE\Epic Games\UE_5.9",
    [switch] $PrepareOnly,
    [switch] $Play,
    [switch] $TestArea
)
$ErrorActionPreference = 'Stop'
$root = Split-Path -Parent $PSScriptRoot
$preview = Join-Path $root 'Saved\Preview'
if ($TestArea) { $preview = Join-Path $root 'Saved\PreviewQA' }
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
    ForEach-Object { $_ -replace '^\s*GlobalDefaultGameMode\s*=.*$', 'GlobalDefaultGameMode=/Game/Frontier/Playtest/BP_TestMode.BP_TestMode_C' }

# Keep the preview independent of the C++ module and the rest of the campaign.
$files = @('Content\Maps\RedArsenal.umap', 'Content\FrontierData\Arsenal.json',
    'Content\FrontierData\Pilots.json', 'Config\DefaultInput.ini',
    'Content\Frontier\Textures\DuneMetalWear.uasset',
    'Content\Frontier\Textures\DuneSandField.uasset')
foreach ($dir in 'Surfaces','Pilots','Playtest') {
    $subdir = Join-Path 'Content\Frontier' $dir
    $assets = @(Get-ChildItem -LiteralPath (Join-Path $root $subdir) -Filter '*.uasset' -File)
    if (!$assets.Count) { throw "Missing $subdir" }
    foreach ($asset in $assets) { $files += Join-Path $subdir $asset.Name }
}
foreach ($file in $files) {
    if (!(Test-Path -LiteralPath (Join-Path $root $file) -PathType Leaf)) {
        throw "Missing Arsenal asset: $file"
    }
}

foreach ($file in $files) {
    [void][System.IO.Directory]::CreateDirectory((Split-Path -Parent (Join-Path $preview $file)))
    Copy-Item -LiteralPath (Join-Path $root $file) -Destination (Join-Path $preview $file) -Force
}
$utf8 = [System.Text.UTF8Encoding]::new($false)
[System.IO.File]::WriteAllLines((Join-Path $preview 'Config\DefaultEngine.ini'), [string[]]$config, $utf8)
[System.IO.File]::WriteAllText($project, ($descriptor | ConvertTo-Json -Depth 20), $utf8)
Write-Output $project
if (!$PrepareOnly) {
    $arguments = '"{0}"' -f $project
    if ($Play) {
        $arguments += ' -game -windowed -ResX=1280 -ResY=720 -dx11 -NoSplash -NoPython'
    }
    Start-Process -FilePath $editor -ArgumentList $arguments -WorkingDirectory $preview -WindowStyle Normal
}
