# Material preparation uses the compiled FrontierEditor module. Build.ps1 alone
# remains compilation-only. No maps, existing parent graphs or saves are edited.
[CmdletBinding()]
param([string]$UnrealRoot="$env:USERPROFILE\Epic Games\UE_5.9", [switch]$VerifyOnly, [switch]$ListPackages)
$ErrorActionPreference='Stop'
$root=Split-Path -Parent $PSScriptRoot
$subdir=Join-Path $root 'Content\Frontier\Surfaces\Relief'
$materialNames=@('Receiver','Actuator','Chitin','Alloy','Vehicle','Armour','Deck','Dry','Frost','Orbital',
    'Ground','Dock','DockFloor','Ship','Pathfinder','Vanguard','Lifeline','Relay','Bulwark','Breacher')
$textureNames=@('Machined','Woven','Shale','Carapace','Deck','Ice')
$expected=@($materialNames|ForEach-Object {"M_PF_$_.uasset"})+@($textureNames|ForEach-Object {"T_PF_$_.uasset"})
if ($ListPackages) { $expected; return }
function Get-MissingFrontierPackages {
    foreach ($item in $expected) {
        $path=Join-Path $subdir $item
        if (!(Test-Path -LiteralPath $path -PathType Leaf) -or (Get-Item -LiteralPath $path).Length -lt 256) { $item }
    }
}
$missing=@(Get-MissingFrontierPackages)
if (!$missing.Count) { Write-Output 'Frontier surface packages present (26/26).'; return }
if ($VerifyOnly) { throw "Missing $($missing.Count) Frontier packages." }
$binary=Join-Path $UnrealRoot 'Engine\Binaries\Win64\UnrealEditor-Cmd.exe'
$project=Join-Path $root 'Frontier.uproject'
$python=Join-Path $PSScriptRoot 'Relief.py'
$dll=Join-Path $root 'Binaries\Win64\UnrealEditor-Frontier.dll'
$cache=Join-Path $root 'Saved\Relief'
$log=Join-Path $cache "Relief-$PID.log"
foreach ($path in @($binary,$project,$python,$dll)) {
    if (!(Test-Path -LiteralPath $path -PathType Leaf)) { throw "Missing $path. Compile FrontierEditor first." }
}
[void][IO.Directory]::CreateDirectory($cache)
$flags=@(('"' + $project + '"'),'-run=pythonscript',('-script="'+$python+'"'),'-FrontierBakeRelief',
         '-nullrhi','-unattended','-nosound','-NoP4','-NoLiveCoding','-NoSplash','-NoEpicPortal',
         '-NoOnlineSubsystem','-NoCrashDialog','-NoNetwork','-NoEOS','-NoAnalytics','-NoSendAnalytics',
         '-NoCrashReportClient','-NoCrashReports','-NoSourceControl','-NoTurnkey','-NoSharedDDC',
         '-NoZenAutoLaunch','-NoZen','-NoZenService','-DDC=(EnginePak=InstalledEnginePak,Local)',
         '-ini:Engine:[HTTP]:bEnableHttp=False,[HTTP]:bUseNullHttp=True',
         '-DisablePlugins=Bridge,Fab,EOSShared,EOSOverlayInputProvider,OnlineServicesEOS,OnlineServicesEOSGS,OnlineServicesEpicCommon,OnlineSubsystemEOS,SocketSubsystemEOS,EOSVoiceChat,EditorTelemetry,RuntimeTelemetry,StudioTelemetry,HttpInsights,AIAssistant,LauncherChunkInstaller,ModelContextProtocol',
         ('-abslog="'+$log+'"'))
$run=Start-Process -FilePath $binary -ArgumentList $flags -WorkingDirectory $root -Wait -PassThru -NoNewWindow
if ($run.ExitCode -ne 0 -or !(Test-Path -LiteralPath $log) -or
    !(Select-String -Quiet -LiteralPath $log -SimpleMatch 'FRONTIER_RELIEF baked 6 maps at 2048') -or
    !(Select-String -Quiet -LiteralPath $log -SimpleMatch 'FRONTIER_RELIEF PASS maps=6 materials=20')) {
    throw "Frontier asset preparation failed. Check $log"
}
$missing=@(Get-MissingFrontierPackages)
if ($missing.Count) { throw "Missing packages after import: $missing" }
Write-Output 'Frontier material preparation complete (6 textures, 20 materials).'
