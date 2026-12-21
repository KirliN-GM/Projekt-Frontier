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
& $dotnet $tool FrontierEditor Win64 Development "-Project=$project" "-Log=$logs\FrontierBuild.log" -NoHotReloadFromIDE -MaxParallelActions=4 -NoUBA "-UBARootDir=$logs\ToolHome\UBA"
if ($LASTEXITCODE -ne 0) { throw "UnrealBuildTool exited with $LASTEXITCODE. See $logs\FrontierBuild.log" }

# This secondary query belongs to the same build. Keep the compiler's Trace.uba intact.
& $dotnet $tool -Mode=QueryTargets -Session=FrontierTargets "-Project=$project" "-Output=$root\Intermediate\TargetInfo.json" -IncludeAllTargets -DontIncludeParentAssembly -DontIncludeProgramTargets "-Log=$logs\FrontierTargets.log"
if ($LASTEXITCODE -ne 0) { throw "QueryTargets failed. See $logs\FrontierTargets.log" }
$targets = (Get-Content -LiteralPath "$root\Intermediate\TargetInfo.json" -Raw | ConvertFrom-Json).Targets
if ($targets.Name -notcontains 'Frontier' -or $targets.Name -notcontains 'FrontierEditor') { throw 'Missing game or editor target' }
