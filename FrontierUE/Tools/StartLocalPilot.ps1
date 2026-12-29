# Windows Development. Each seat has a separate local profile retained across sessions.
# Join a PvP duel with -Seat 2 -Duel. Without -Duel, -Party 2 stays co-op.
# Start one interactive client. Do not copy, rename or import another player's save.
[CmdletBinding()]
param(
    [Parameter(Mandatory)][ValidateRange(1,10)][int]$Seat,
    [ValidateRange(1,15)][int]$Map=1,
    [ValidateSet(2,3,6,10)][int]$Party=3,
    [switch]$Duel,
    [ValidateRange(1,8)][int]$Channel=1,
    [ValidateRange(0,5)][int]$Class=0,
    [switch]$Menu
)
$ErrorActionPreference='Stop'
$root=Split-Path -Parent $PSScriptRoot
$package=Join-Path $root 'Builds\Windows\Frontier'
$exe=Join-Path $package 'Binaries\Win64\Frontier.exe'
if (!(Test-Path -LiteralPath $exe -PathType Leaf)) { throw "Windows build missing: $exe" }
if ($Duel) {
    if ($Menu -or ($PSBoundParameters.ContainsKey('Party') -and $Party -ne 2)) { throw 'A duel uses -Duel with two players and direct join.' }
    $Party=2
}
if (!$Menu -and $Seat -gt $Party) { throw 'Seat exceeds player count.' }
$profile=Join-Path $root "Saved\LocalPlayers\Pilot$Seat"
$mailbox=Join-Path $package 'Saved\FrontierDeferred'
$flags=@('-windowed','-ResX=1280','-ResY=720','-nosplash','-NoAnalytics','-NoSound','-NoOnlineSubsystem',
    '-NoEpicPortal','-NoEOS','-NoSendAnalytics','-NoP4','-NoVSync','-ExecCmds="t.MaxFPS 40"',
    '-DisablePlugins=RuntimeTelemetry,StudioTelemetry,EditorTelemetry,HttpInsights,OnlineSubsystemEOS,EOSShared,EOSVoiceChat,ModelContextProtocol',
    '-ini:Engine:[HTTP]:bEnableHttp=False,[HTTP]:bUseNullHttp=True',
    ('-UserDir="'+$profile+'"'),('-FrontierMailbox="'+$mailbox+'"'))
if (!$Menu) {
    $level=if ($Map -eq 1) { 'MapOne' } else { 'RedArsenal' }
    $url="/Game/Maps/$level"+"?Mission=$Map"+"?Party=$Party"+"?Port=$($Channel+27890)"+"?Pilot=$Class"+"?Link=Join"
    if ($Duel) { $url+='?Duel=1' }
    $flags=@($url)+$flags
}
# This is an interactive client controlled by the local player.
Start-Process -FilePath $exe -WorkingDirectory (Split-Path -Parent $exe) -ArgumentList $flags -WindowStyle Normal
Write-Output "Local profile $Seat at $profile"
