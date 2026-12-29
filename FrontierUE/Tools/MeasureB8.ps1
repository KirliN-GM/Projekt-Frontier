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
$scenes=@('','Landing','Crowd','Impact','Fall','Boss')
function Get-B8Value([double[]]$numbers,[int]$quantile){
    if(!$numbers.Count){return $null}
    if(!$quantile){return [math]::Round(($numbers|Measure-Object -Average).Average,4)}
    [array]::Sort($numbers)
    [math]::Round($numbers[[int][math]::Ceiling($numbers.Count*$quantile/100.0)-1],4)
}
function Read-B8Stats($csv,$peak,$rate,$rep,$arm){
    $stream=[IO.File]::OpenText($csv)
    $cache=@{}
    try {
        # UE appends counters on first use. Older rows legitimately have
        # fewer columns. The final header precedes the metadata trailer.
        $columns=(Get-Content -LiteralPath $csv -Tail 2)[0].Split(',')
        $first=$stream.ReadLine().Split(',')
        if(($first -join ',') -cne ($columns[0..($first.Count-1)] -join ',')){throw 'Invalid CSV column order'}
        $idx=@{}
        foreach($key in @('FrameTime','GameThreadTime','RenderThreadTime','GPUTime','GPUMem/LocalUsedMB','RHI/DrawCalls',
            'Phase','SceneMs','Hits','Used','SaveMs','SkinMs','DecodeMs','UploadKiB','Skinned','Detail','DeathSkins','Drawn','Tris','DecodedMiB')){
            $at=[array]::IndexOf($columns,$key)
            if($at -lt 0){$at=[array]::IndexOf($columns,"FrontierB8/$key")}
            if($at -lt 0 -and $key -notin @('GPUTime','GPUMem/LocalUsedMB')){throw "Unavailable counter $key in $csv"}
            if($at -ge 0){$idx[$key]=$at}
        }
        foreach($i in 1..5){
            $cache[$i]=@{}
            foreach($key in $idx.Keys){$cache[$i][$key]=[Collections.Generic.List[double]]::new()}
        }
        $flight=0
        while(!$stream.EndOfStream){
            $line=$stream.ReadLine()
            if(!$line -or $line[0] -eq '['){continue}
            $cells=$line.Split(',')
            if($cells.Count -gt $columns.Count -or $cells[0] -eq $columns[0]){continue}
            $i=[int][double]$cells[$idx.Phase]
            if($i -lt 1 -or $i -gt 5){continue}
            if($i -eq 1){$flight++;if($flight -le $rate){continue}}
            if($i -eq 5 -and [double]$cells[$idx.SceneMs] -ge 15000){continue}
            foreach($key in $idx.Keys){
                $v=[double]$cells[$idx[$key]]
                if(![double]::IsFinite($v)){throw "Nonfinite $key"}
                $cache[$i][$key].Add($v)
            }
        }
    }finally{$stream.Dispose()}
    foreach($i in 1..5){
        $c=$cache[$i]
        if($c.FrameTime.Count -lt $rate*2){throw "Too few $($scenes[$i]) frames in $csv"}
        $row=[ordered]@{Hz=$rate;Map=$Map;Pass=$rep;Policy=$arm;Scene=$scenes[$i];Frames=$c.FrameTime.Count;PeakMiB=[math]::Round($peak/1MB,1)}
        $stats=[ordered]@{FrameMedian='FrameTime,50';FrameP95='FrameTime,95';FrameP99='FrameTime,99';FrameMax='FrameTime,100';
            GameP95='GameThreadTime,95';RenderP95='RenderThreadTime,95';GPUP95='GPUTime,95';VRAMP95='GPUMem/LocalUsedMB,95';
            DrawsP95='RHI/DrawCalls,95';SkinMean='SkinMs,0';SkinP95='SkinMs,95';SkinP99='SkinMs,99';UploadMean='UploadKiB,0';
            SkinnedMean='Skinned,0';DetailPeak='Detail,100';SaveMax='SaveMs,100';DecodeMax='DecodeMs,100';RigPeakMiB='DecodedMiB,100';TrianglesMax='Tris,100'}
        foreach($k in $stats.Keys){
            $key,$n=$stats[$k].Split(',')
            $row[$k]=Get-B8Value $c[$key] $n
            if($k -in 'GPUP95','VRAMP95' -and $row[$k] -le 0){$row[$k]=$null}
        }
        $row.Hits=[int]($c.Hits|Measure-Object -Sum).Sum
        $row.Kits=[int]($c.Used|Measure-Object -Sum).Sum
        $row.DeathFrames=@($c.DeathSkins|Where-Object {$_ -gt 0}).Count
        if($row.FrameMedian -le 0 -or $row.DrawsP95 -le 0 -or
            ($i -eq 2 -and (Get-B8Value $c.Drawn 50) -lt 24) -or
            ($i -eq 3 -and ($row.Hits -lt 240 -or $row.Kits -ne 4 -or $row.SaveMax -le 0)) -or
            ($i -eq 4 -and !$row.DeathFrames) -or
            ($i -eq 5 -and ($row.DetailPeak -lt 1 -or $row.TrianglesMax -lt 120000))){
            throw "Missing $($scenes[$i]) stress case $($row|ConvertTo-Json -Compress)"
        }
        [pscustomobject]$row
    }
}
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
