# Repeatable migration checks. Does not install anything or modify Unity.
[CmdletBinding()]
param([string] $UnrealRoot = "$env:USERPROFILE\Epic Games\UE_5.9")
$ErrorActionPreference = 'Stop'
$root = Split-Path -Parent $PSScriptRoot
$vswhere = "${env:ProgramFiles(x86)}\Microsoft Visual Studio\Installer\vswhere.exe"
$vs = & $vswhere -latest -products '*' -requires Microsoft.VisualStudio.Component.VC.Tools.x86.x64 -property installationPath
if (!$vs) { throw 'MSVC compiler not found' }
$compiler = Get-ChildItem "$vs\VC\Tools\MSVC\*\bin\Hostx64\x64\cl.exe" -File |
    Sort-Object -Property FullName -Descending | Select-Object -First 1
if (!$compiler) { throw 'MSVC x64 compiler not found' }
[void][System.IO.Directory]::CreateDirectory((Join-Path $root 'Saved'))
Push-Location -LiteralPath $root
try {
    foreach ($tool in @('MigrateData','Arsenal','MediaInventory')) {
        & node "Tools/$tool.cjs" --check
        if ($LASTEXITCODE) { throw "$tool failed" }
    }
    & node --test Tools/Data.test.cjs Tools/Media.test.cjs
    if ($LASTEXITCODE) { throw 'Source validation failed' }
    foreach ($std in @('c++17','c++20')) {
        & $compiler.FullName /nologo /W4 /WX /permissive- "/std:$std" /c 'Tools\Duel.test.cpp' '/FoSaved\Duel.test.obj'
        if ($LASTEXITCODE) { throw "Duel tests failed on $std" }
    }
    $media = Get-Content 'Content\FrontierData\Media.json' -Raw -Encoding UTF8 | ConvertFrom-Json
    foreach ($entry in $media.assets) {
        $path = $entry.package.Replace('/Game/', 'Content/') + '.uasset'
        if (!(Test-Path -LiteralPath $path -PathType Leaf)) { throw "Missing $path" }
    }
    $project = & "$PSScriptRoot\Preview.ps1" -PrepareOnly -UnrealRoot $UnrealRoot
    $editor = Join-Path $UnrealRoot 'Engine\Binaries\Win64\UnrealEditor-Cmd.exe'
    $log = Join-Path $root 'Saved\ValidateLevel.log'
    $cache = [Environment]::GetEnvironmentVariable('UE-LocalDataCachePath','Process')
    try {
        [Environment]::SetEnvironmentVariable('UE-LocalDataCachePath', "$root\Saved\Cache",'Process')
        & $editor $project -run=pythonscript "-script=$PSScriptRoot\VerifyMap.py" -unattended -NoP4 -nullrhi -NoSound -nosplash -nopause -NoLiveCoding -NoCrashDialog -Multiprocess '-DDC=(Local)' -NoAssetRegistryCache -NoEditorDomain -NoAnalytics -NoCompileShaders "-abslog=$log"
        if ($LASTEXITCODE) { throw "Unreal map validation failed ($LASTEXITCODE). See $log" }
        $result = Select-String -Path $log -Pattern 'FRONTIER_MAP_VERIFIED'
        if (!$result) { throw "No map validation result. See $log" }
        Write-Output $result.Line
    } finally {
        [Environment]::SetEnvironmentVariable('UE-LocalDataCachePath',$cache,'Process')
    }
} finally {
    Pop-Location
}
