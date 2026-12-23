# Run the cooked Development game using its own PAK and shaders, without an editor.
[CmdletBinding()]
param([string]$Package,[string]$Output)
$ErrorActionPreference='Stop'
$root=Split-Path -Parent $PSScriptRoot
if (!$Package){$Package=Join-Path $root 'Builds\Windows'}
if (!$Output){$Output=Join-Path $root 'Saved\WindowsQA'}
$exe=Join-Path $Package 'Frontier\Binaries\Win64\Frontier.exe'
foreach($item in $exe,(Join-Path $Package 'Frontier.exe')){
    if(!(Test-Path -LiteralPath $item -PathType Leaf)){throw "Missing $item"}
}
$packs=Get-ChildItem (Join-Path $Package 'Frontier\Content\Paks') -Filter '*.pak' -File
if(!$packs.Count){throw 'Missing Windows content'}
[void][IO.Directory]::CreateDirectory($Output)
$log=Join-Path $Output 'GameUI.log'
$flags=@('/Game/Maps/RedArsenal','-FrontierMenuTest','-DeckFlow','-unattended','-nosplash','-NoSound',
    '-benchmark','-fps=30','-seconds=12','-windowed','-RenderOffscreen','-ResX=1280','-ResY=720',
    '-NoP4','-NoCrashDialog','-NoLoadingScreen','-NoCrashReportClient','-NoOnlineSubsystem','-NoEOS','-NoNetwork',
    '-NoAnalytics','-NoEpicPortal','-NoSendAnalytics','-NoScreenMessages','-NoLogTimes','-forcelogflush',
    '-ini:Engine:[HTTP]:bEnableHttp=False,[HTTP]:bUseNullHttp=True',
    ('-UserDir="'+$Output+'"'),('-abslog="'+$log+'"'))
$begin=Get-Date
$run=Start-Process -FilePath $exe -WorkingDirectory (Split-Path -Parent $exe) -ArgumentList $flags -WindowStyle Hidden -PassThru
if(!$run.WaitForExit(240000)){ $run.Kill(); throw "Windows game timed out. Check $log" }
if($run.ExitCode -ne 0 -or !(Test-Path -LiteralPath $log) -or (Get-Item $log).LastWriteTime -lt $begin){
    throw "Windows game failed or did not log. Exit $($run.ExitCode). Check $log"
}
$txt=[IO.File]::ReadAllText($log)
if($txt -match '(?m)^Log\w+: Error: |Fatal error:|Ensure condition failed|TravelFailure|FRONTIER_MENU_TEST FAIL|Failed to compile Material|Failed to find shader') {
    throw "Windows content error. Check $log"
}
foreach($token in 'FRONTIER_MENU_TEST PASS','FRONTIER_CREATURE rigs=42','FRONTIER_MENU_SHOT frame=61 medic','FRONTIER_MENU_SHOT frame=67 classes'){
    if(!$txt.Contains($token)){throw "Missing $token in $log"}
}
$count=[regex]::Matches($txt,'FRONTIER_MENU_SHOT frame=').Count
if($count -ne 25){throw "Only $count views in $log"}
Write-Output "PASS cooked Windows game, $count UI views, 42 rigs, code $($run.ExitCode)"
