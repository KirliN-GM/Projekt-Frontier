#Requires -Version 7.0
param([string]$Package,[Parameter(Mandatory)][string]$Output,
    [ValidateSet(30,60)][int[]]$Hz=@(30,60),
    [ValidateRange(1,8)][int]$Passes=3,[ValidateRange(2,21)][ValidateScript({$_ -ne 16})][int]$Map=15)
$ErrorActionPreference='Stop'
if(!$Package){$Package=Join-Path (Split-Path -Parent $PSScriptRoot) 'Builds\Windows'}
$exe=(Resolve-Path -LiteralPath (Join-Path $Package 'Frontier\Binaries\Win64\Frontier.exe')).Path
$Output=$ExecutionContext.SessionState.Path.GetUnresolvedProviderPathFromPSPath($Output)
if(Test-Path -LiteralPath $Output){throw 'Use a new empty run directory.'}
if(!$Hz -or ($Hz|Sort-Object -Unique).Count -ne $Hz.Count){throw 'Invalid rates'}
[void][IO.Directory]::CreateDirectory($Output)
. "$PSScriptRoot\FrontierB8Metrics.ps1"
$results=@()
foreach($rate in $Hz){foreach($rep in 1..$Passes){
    $arms=if($rep%2){'Base','B8'}else{'B8','Base'}
    foreach($arm in $arms){
        $path=Join-Path $Output "$rate-$rep-$arm"
        [void][IO.Directory]::CreateDirectory($path)
        $log=Join-Path $path 'Runtime.log'
        $flags=@("/Game/Maps/RedArsenal?Pilot=1?Mission=$($Map)?Launch",'-FrontierVerify','-FrontierFlightTest',
            '-FrontierMobileQA','-FrontierProfile','-FrontierPerfQA','-FrontierKitTrial=0','-seconds=34',
            '-ResX=1280','-ResY=720','-NoVSync','-dx11','-unattended','-nosplash','-NoSound','-benchmark',"-fps=$rate",'-windowed','-RenderOffscreen',
            '-NoP4','-NoCrashDialog','-NoLoadingScreen','-NoCrashReportClient','-NoOnlineSubsystem','-NoEOS','-NoNetwork',
            '-NoAnalytics','-NoEpicPortal','-NoSendAnalytics','-NoScreenMessages','-NoLogTimes',
            '-DisablePlugins=RuntimeTelemetry,StudioTelemetry,EditorTelemetry,HttpInsights,OnlineSubsystemEOS,EOSShared,EOSVoiceChat,ModelContextProtocol',
            '-ini:Engine:[HTTP]:bEnableHttp=False,[HTTP]:bUseNullHttp=True',
            ('-UserDir="'+$path+'"'),('-abslog="'+$log+'"'),('-ExecCmds="csvprofile frames='+($rate*31)+'"'))
        if($arm -eq 'Base'){$flags+='-FrontierPerfBaseline'}
        $proc=Start-Process -FilePath $exe -WorkingDirectory (Split-Path -Parent $exe) -ArgumentList $flags -WindowStyle Hidden -PassThru
        $peak=0L
        $start=Get-Date
        while(!$proc.WaitForExit(125)){
            if(((Get-Date)-$start).TotalSeconds -gt 240){$proc.Kill();throw "Timeout at $path"}
            if(!$proc.HasExited){$proc.Refresh();$peak=[Math]::Max($peak,$proc.PeakWorkingSet64)}
        }
        $body=[IO.File]::ReadAllText($log)
        if($proc.ExitCode -ne 0 -or $body -match '(?m)^Log\w+: Error: |Fatal error:|Ensure condition failed|TravelFailure' -or
            !$body.Contains('FRONTIER_PROFILE mobile=1') -or !$body.Contains("FRONTIER_B8 begin map=$Map count=24 baseline=$([int]($arm -eq 'Base'))") -or
            !$body.Contains('FRONTIER_B8 PASS kits=4') -or !$body.Contains("FRONTIER_FLIGHT END map=$Map pickup=0 skipped=0")){
            throw "Verification failed. Check $log"
        }
        $csv=@(Get-ChildItem "$path\Saved\Profiling\CSV" -Filter '*.csv' -File)
        if($csv.Count -ne 1){throw "No unique capture in $path"}
        $results+=@(Read-B8Stats $csv[0].FullName $peak $rate $rep $arm)
        $results|Export-Csv "$Output\Stats.csv"
        "PASS $rate Hz $rep $arm"
    }
}}
