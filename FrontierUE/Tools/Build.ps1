# Win64 Development editor. Requires Visual Studio C++ and Windows SDK 10.0.22621+.
[CmdletBinding()]
param([string] $UnrealRoot = "$env:USERPROFILE\Epic Games\UE_5.9")
$ErrorActionPreference = 'Stop'
$root = Split-Path -Parent $PSScriptRoot
$engine = Join-Path $UnrealRoot 'Engine'
$project = Join-Path $root 'Frontier.uproject'
$dotnet = Join-Path $engine 'Binaries\ThirdParty\DotNet\10.0\win-x64\dotnet.exe'
$tool = Join-Path $engine 'Binaries\DotNET\UnrealBuildTool\UnrealBuildTool.dll'
$logs = Join-Path $root 'Saved'
[void][System.IO.Directory]::CreateDirectory($logs)
if (!(Test-Path -LiteralPath $tool) -or !(Test-Path -LiteralPath $dotnet)) {
    throw 'Set -UnrealRoot to your UE_5.9 installation directory.'
}
& $dotnet $tool FrontierEditor Win64 Development "-Project=$project" "-Log=$logs\FrontierBuild.log" -NoHotReloadFromIDE -MaxParallelActions=4 -NoUBA
if ($LASTEXITCODE -ne 0) { throw "UnrealBuildTool exited with $LASTEXITCODE. See $logs\FrontierBuild.log" }
