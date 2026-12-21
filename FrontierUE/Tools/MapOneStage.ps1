# Verify the committed content in an isolated Unreal process. With -Rebuild,
# recreate the manifest and exchange meshes, then bake only in Saved/StageOne.
# After review promote Content/Maps/MapOne.umap and Content/Frontier/MapOne together.
[CmdletBinding()]
param([string]$UnrealRoot="$env:USERPROFILE\Epic Games\UE_5.9",[switch]$Rebuild)
$ErrorActionPreference='Stop'
$root=Split-Path -Parent $PSScriptRoot
$stage=Join-Path $root 'Saved\StageOne'
$editor=Join-Path $UnrealRoot 'Engine\Binaries\Win64\UnrealEditor-Cmd.exe'
$project=Join-Path $stage 'StageOne.uproject'
if (!(Test-Path -LiteralPath $editor)) {throw 'Set -UnrealRoot to your UE_5.9 folder.'}
if ($Rebuild) { & node "$PSScriptRoot\MapOne.cjs" }
else { & node "$PSScriptRoot\MapOne.cjs" --check }
if ($LASTEXITCODE) {throw 'MapOne source validation failed'}
foreach ($folder in 'Config','Content\Maps','Content\FrontierData','Content\Frontier\Textures','Content\Frontier\MapOne') {
    [void][IO.Directory]::CreateDirectory((Join-Path $stage $folder))
}
$desc=Get-Content "$root\Frontier.uproject" -Raw -Encoding UTF8|ConvertFrom-Json
$desc.PSObject.Properties.Remove('Modules')
$desc.Description='Frontier scout ship staging'
$utf8=[Text.UTF8Encoding]::new($false)
[IO.File]::WriteAllText($project,($desc|ConvertTo-Json -Depth 10),$utf8)
$ini="[/Script/EngineSettings.GameMapsSettings]`nGameDefaultMap=/Game/Maps/MapOne`nGlobalDefaultGameMode=/Script/Engine.GameModeBase`n"
[IO.File]::WriteAllText("$stage\Config\DefaultEngine.ini",$ini,$utf8)
Copy-Item -LiteralPath "$root\Content\FrontierData\MapOne.json" -Destination "$stage\Content\FrontierData" -Force
foreach ($base in 'Fittings','FlightDeck') {
    Copy-Item -LiteralPath "$root\Content\Frontier\Textures\$base.uasset" -Destination "$stage\Content\Frontier\Textures" -Force
}
if (!$Rebuild) {
    Copy-Item -LiteralPath "$root\Content\Maps\MapOne.umap" -Destination "$stage\Content\Maps" -Force
    Get-ChildItem "$root\Content\Frontier\MapOne" -Filter '*.uasset' -File|ForEach-Object {
        Copy-Item -LiteralPath $_.FullName -Destination "$stage\Content\Frontier\MapOne" -Force
    }
}
$cache=[Environment]::GetEnvironmentVariable('UE-LocalDataCachePath','Process')
try {
    [Environment]::SetEnvironmentVariable('UE-LocalDataCachePath',"$stage\Cache",'Process')
    $flags=@('-unattended','-NoP4','-nullrhi','-NoSound','-NoLiveCoding','-NoCrashDialog','-NoZenAutoLaunch',
        '-NoAssetRegistryCache','-NoEditorDomain','-NoAnalytics','-NoAsyncLoadingThread','-NoShaderWorker',
        '-NoCompileShaders','-NoXGE','-NoUBA','-Multiprocess','-DDC=(Local)')
    if ($Rebuild) {
        & $editor $project -run=pythonscript "-script=$PSScriptRoot\MapOne.py" @flags -ShipBake "-abslog=$stage\BakeShip.log"
        if ($LASTEXITCODE) {throw "Ship bake failed. See $stage\BakeShip.log"}
    }
    & $editor $project -run=pythonscript "-script=$PSScriptRoot\MapOne.py" @flags "-abslog=$stage\VerifyShip.log"
    if ($LASTEXITCODE -or !(Select-String -LiteralPath "$stage\VerifyShip.log" -Pattern 'FRONTIER_SHIP_VERIFIED')) {
        throw "Ship verification failed. See $stage\VerifyShip.log"
    }
} finally {
    [Environment]::SetEnvironmentVariable('UE-LocalDataCachePath',$cache,'Process')
}
