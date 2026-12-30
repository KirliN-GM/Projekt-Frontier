# Run two shortened fixtures through the game instance, loopback authority and personal receipts.
[CmdletBinding()]
param([ValidateSet(2,6,10)][int]$Players=2,[ValidateRange(1,30)][int]$Arena=30,
      [ValidateRange(0,4)][int]$Rules=0,[ValidateRange(20000,64000)][int]$Port=29814,
      [string]$Engine="$env:USERPROFILE\Epic Games\UE_5.9")
$ErrorActionPreference='Stop'
$Root=Split-Path -Parent $PSScriptRoot
$Run=Join-Path $Root ('Saved\ArenaQueue_'+[guid]::NewGuid().ToString('N').Substring(0,8))
$Mailbox=Join-Path $Run 'FrontierDeferred'
[void][IO.Directory]::CreateDirectory($Mailbox)
$Project=Join-Path $Root 'Frontier.uproject'
$Exe=Join-Path $Engine 'Engine\Binaries\Win64\UnrealEditor-Cmd.exe'
$All=@()
"RUN=$Run"
$Common=@('-game','-FrontierNetProbe','-FrontierQueueTest','-nullrhi','-seconds=160','-unattended','-nosplash','-NoSound','-NoVSync',
    '-NoP4','-NoLoadingScreen','-NoCrashDialog','-NoCrashReportClient','-NoOnlineSubsystem','-NoEOS','-NoAnalytics',
    '-NoEpicPortal','-NoSendAnalytics','-NoScreenMessages','-NoLogTimes','-forcelogflush','-Multiprocess','-NoAutoSDK','-NoTurnkey',
    '-NoUBA','-NoXGE','-NoDependsGathering','-NoMessaging','-NoZen','-NoSharedDDC','-NoRemoteShaderCompile','-FrontierMobileQA','-corelimit=2','-DDC=(EnginePak=InstalledEnginePak,Local)',
    '-DisablePlugins=RuntimeTelemetry,StudioTelemetry,EditorTelemetry,HttpInsights,OnlineSubsystemEOS,EOSShared,EOSVoiceChat,ModelContextProtocol,AIAssistant,LauncherChunkInstaller,Sentry',
    '-ini:Engine:[HTTP]:bEnableHttp=False,[HTTP]:bUseNullHttp=True,[Zen]:AutoLaunch=False,[CrashReportClient]:bSendLogFile=False,[CrashReportClient]:bAgreeToCrashUpload=False,[CrashReportClient]:bSendUnattendedBugReports=False,[DevOptions.Shaders]:bAllowAsynchronousShaderCompiling=False,[/Script/Engine.Engine]:MediumFontName=/Engine/EngineFonts/Roboto.Roboto,[/Script/Engine.Engine]:SmallFontName=/Engine/EngineFonts/Roboto.Roboto','-ExecCmds="t.MaxFPS 40"')

$Duel=[int]($Players -eq 2)
for($i=0;$i -le $Players;$i++){
    $Side=if($i){'Join'}else{'Server'}
    $Map=if($i){0}else{$Arena}
    $URL="/Game/Maps/RedArsenal?Mission=2?Party=$( $Players )?Duel=$( $Duel )?Port=$( $Port )?Pilot=$($i%6)?Arena=$( $Map )?Rules=$( $Rules )?Link=$Side"
    $Profile=Join-Path $Run "C9Pilot$i"
    [void][IO.Directory]::CreateDirectory($Profile)
    $Log=Join-Path $Run "p$i.log"
    $Options=@(('"'+$Project+'"'),$URL)+$Common+@(('-UserDir="'+$Profile+'"'),('-abslog="'+$Log+'"'),('-FrontierMailbox="'+$Mailbox+'"'))
    $App=Start-Process -FilePath $Exe -WorkingDirectory (Split-Path $Exe) -WindowStyle Hidden -ArgumentList $Options -PassThru
    $All+=@([pscustomobject]@{App=$App;Log=$Log;Pilot=$i})
    if($i -eq 0){
        $Until=[DateTime]::UtcNow.AddSeconds(100)
        while((!(Test-Path $Log) -or !(Select-String -Path $Log -Pattern 'FRONTIER_LINK READY'))){
            if($App.HasExited -or [DateTime]::UtcNow -gt $Until){throw "No server in $Run"}
            Start-Sleep -Milliseconds 300
        }
    }
}
$Seats=@()
$New=$null
foreach($Job in $All){
    if(!$Job.App.WaitForExit(220000) -or $Job.App.ExitCode -ne 0){throw "UE timeout or error at $($Job.Log)"}
    $Text=Get-Content -LiteralPath $Job.Log -Raw
    if($Text -match 'FRONTIER_LINK FAILED|Fatal error|Ensure condition failed|Log\w+: Error:'){throw "UE error at $($Job.Log)"}
    if(!$Job.Pilot){
        if($Text -notmatch "FRONTIER_QUEUE server next=(\d+) last=$Arena count=$Players fresh=1"){throw 'No second round'}
        $New=[int]$Matches[1]
        if($New -eq $Arena -or $New -notin 1..30 -or $Text -notmatch "FRONTIER_QUEUE PASS server=$Players" -or
            [regex]::Matches($Text,'FRONTIER_QUEUE accepted seat=\d+ team=\d retained=1').Count -ne $Players){throw 'Server rematch mismatch'}
        continue
    }
    $A=[regex]::Match($Text,'FRONTIER_QUEUE first seat=(\d+) id=(\d+) role=(\d+) team=(\d) receipt=1')
    $B=[regex]::Match($Text,'FRONTIER_QUEUE PASS seat=(\d+) id=(\d+) role=(\d+) team=(\d) receipt=1')
    if(!$A.Success -or !$B.Success -or [int]$A.Groups[2].Value -ne $Arena -or [int]$B.Groups[2].Value -ne $New){throw "Bad arena at $($Job.Log)"}
    foreach($Idx in 1,3,4){if($A.Groups[$Idx].Value -ne $B.Groups[$Idx].Value){throw 'Identity or team changed'}}
    $Seats+=[int]$A.Groups[1].Value
}
if(($Seats|Sort-Object -Unique).Count -ne $Players){throw 'Repeated seat'}
if(@(Get-ChildItem -LiteralPath $Mailbox -File -Recurse -Filter '*.outcome').Count -ne 2*$Players){throw 'Receipt count'}
"FRONTIER_QUEUE PASS players=$Players old=$Arena new=$New payouts=$(2*$Players)"
