[CmdletBinding()]
param(
    [string]$Engine="$env:USERPROFILE\Epic Games\UE_5.9\Engine",
    [ValidateSet('Solo','Duo','Trio','Survival','Catalog','All')][string]$Mode='All',
    [string]$Output
)
# Isolated UE worlds. No connection, installation or reads from the user's profile.
$ErrorActionPreference='Stop'
$Root=Split-Path -Parent $PSScriptRoot
$UE=Join-Path $Engine 'Binaries\Win64\UnrealEditor-Cmd.exe'
$Project=Join-Path $Root 'Frontier.uproject'
if(!$Output){$Output=Join-Path $Root 'Saved\WindowsQA\Recovery'}
$Output=Join-Path ($ExecutionContext.SessionState.Path.GetUnresolvedProviderPathFromPSPath($Output)) ([guid]::NewGuid().ToString('N'))
$Common=@('-game','-FrontierVerify','-benchmark','-fps=30','-seconds=300','-NullRHI','-ResX=640','-ResY=360',
    '-Multiprocess','-NoTurnkey','-NoDependsGathering','-NoMessaging','-NoAutoSDK','-NoZen','-NoRemoteShaderCompile','-NoUBA','-NoXGE',
    '-corelimit=4','-NoSharedDDC','-NoSound','-FrontierMobileQA','-NoP4','-NoNetwork','-unattended','-nosplash','-NoLoadingScreen',
    '-NoCrashDialog','-NoCrashReportClient','-NoOnlineSubsystem','-NoEOS','-NoAnalytics','-NoEpicPortal','-NoSendAnalytics','-NoScreenMessages',
    '-DDC=(EnginePak=InstalledEnginePak,Local)','-ini:Engine:[DevOptions.Shaders]:bAllowAsynchronousShaderCompiling=False',
    '-DisablePlugins=RuntimeTelemetry,StudioTelemetry,EditorTelemetry,HttpInsights,OnlineSubsystemEOS,EOSShared,EOSVoiceChat,ModelContextProtocol,AIAssistant,LauncherChunkInstaller,Sentry',
    '-ini:Engine:[HTTP]:bEnableHttp=False,[HTTP]:bUseNullHttp=True','-stdout','-NoLogTimes','-forcelogflush')
function Invoke-FrontierRecovery {
    param([string]$Case,[int]$Size,[int]$Read=0)
    $UserDir=Join-Path $Output $Case
    [void][IO.Directory]::CreateDirectory($UserDir)
    $Base=Join-Path $UserDir "Run$Read"
    $URL='/Game/Maps/MapOne?Pilot=1?Mission=1?Launch'
    $Options=@()
    $IsWaves=[int]($Case -eq 'Survival')
    $Maps=@((1..15)+(17..21))
    if($IsWaves){
        $URL='/Game/Maps/RedArsenal?Mission=19?Pilot=1?Survival=1?Launch'
        $Maps=@(19)
    }else{$Options+='-FrontierAllMaps'}
    if($Size){$Options+="-FrontierCoopTest=$Size"}
    if($Case -eq 'Catalog'){
        $Options+=@('-FrontierHeadless','-FrontierIdentityTest','-FrontierTraversalTest')
        if($Read){$Options+='-FrontierIdentityRead'}
    }else{$Options+='-FrontierDisengageTest'}
    $ArgsUE=@(('"'+$Project+'"'),$URL)+$Common+$Options+@(('-UserDir="'+$UserDir+'"'),('-abslog="'+$Base+'.log"'))
    $Job=Start-Process -FilePath $UE -ArgumentList $ArgsUE -WindowStyle Hidden -PassThru -RedirectStandardOutput "$Base.out" -RedirectStandardError "$Base.err"
    if(!$Job.WaitForExit(600000)){ $Job.Kill(); throw "Timeout $Base" }
    $Job.WaitForExit()
    $Log=[IO.File]::ReadAllText("$Base.log")
    if($Job.ExitCode -or $Log -match 'FRONTIER_\w+ FAIL|Fatal error|Assertion failed|Ensure condition failed|TravelFailure'){throw "UE failure $Base"}
    $Records=0
    foreach($Map in $Maps){
        $Pattern="FRONTIER_DISENGAGE PASS map=$Map crew=$Size survival=$IsWaves checks=(\d+) errors=0"
        if($Case -eq 'Catalog'){
            foreach($Audit in 'JUMP_AUDIT','TRAVERSAL_AUDIT','WORLD_RESTORE'){
                if([regex]::Matches($Log,"FRONTIER_$Audit PASS map=$Map\b").Count -ne 1){throw "Missing $Audit $Map"}
            }
            $Pattern="FRONTIER_IDENTITY PASS map=$Map size=$Size read=$Read records=(\d+) fresh=\w+ changed=\w+"
        }
        $Proof=[regex]::Matches($Log,$Pattern)
        if($Proof.Count -ne 1){throw "Missing or duplicate check $Pattern in $Base"}
        $Records+=[int]$Proof[0].Groups[1].Value
        if($Case -eq 'Catalog'){
            $Token=$Proof[0].Value.Replace("read=$Read","read=0")
            if(!$Read){$Catalog[$Map]=$Token}
            elseif($Catalog[$Map] -cne $Token){throw "State diverged after reload on $Map"}
        }
    }
    "PASS $Case size=$Size read=$Read maps=$($Maps.Count) checksOrObjects=$Records log=$Base.log"
}
$Previous=[Environment]::GetEnvironmentVariable('UE-LocalDataCachePath','Process')
try{
    [Environment]::SetEnvironmentVariable('UE-LocalDataCachePath',"$Root\Saved\Cache",'Process')
    $Catalog=@{}
    foreach($Case in 'Solo','Duo','Trio','Survival','Catalog'){
        if($Mode -ne 'All' -and $Case -ne $Mode){continue}
        $Size=@{Solo=0;Duo=2;Trio=3;Survival=0;Catalog=3}[$Case]
        Invoke-FrontierRecovery $Case $Size
        if($Case -eq 'Catalog'){Invoke-FrontierRecovery $Case $Size 1}
    }
}finally{
    [Environment]::SetEnvironmentVariable('UE-LocalDataCachePath',$Previous,'Process')
}
