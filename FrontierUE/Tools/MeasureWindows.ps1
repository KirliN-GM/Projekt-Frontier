# Run in isolation. DX11 desktop with the optional mobile policy, never Android.
[CmdletBinding()]
param([string]$Package,[string]$Output,[int[]]$Maps=@(1,4,15),[switch]$MobilePreview,
      [ValidateRange(0,5)][int]$Pilot=5,[ValidateRange(1,10)][int]$Repeats=1)
$ErrorActionPreference='Stop'
$root=Split-Path -Parent $PSScriptRoot
if (!$Package){$Package=Join-Path $root 'Builds\Windows'}
if (!$Output){$Output=Join-Path $root 'Saved\WindowsQA\Metrics'}
$exe=Join-Path $Package 'Frontier\Binaries\Win64\Frontier.exe'
if(!(Test-Path -LiteralPath $exe -PathType Leaf)){throw "No game at $exe"}
$layout=if($MobilePreview){'MobilePreview'}else{'Desktop'}
foreach($id in $Maps){
    if($id -lt 1 -or $id -gt 15){throw "Invalid map $id"}
    for($rep=1;$rep -le $Repeats;++$rep) {
        $path=Join-Path $Output "$layout-$id-$rep"
        [void][IO.Directory]::CreateDirectory($path)
        $log=Join-Path $path 'Runtime.log'
        $map=if($id -eq 1){'MapOne'}else{'RedArsenal'}
        $flags=@("/Game/Maps/$($map)?Pilot=$($Pilot)?Mission=$($id)?Launch",
            '-FrontierVerify','-FrontierProfile','-seconds=12','-ResX=1280','-ResY=720','-NoVSync',
            '-dx11','-unattended','-nosplash','-NoSound','-benchmark','-fps=30','-windowed','-RenderOffscreen',
            '-NoP4','-NoCrashDialog','-NoLoadingScreen','-NoCrashReportClient','-NoOnlineSubsystem','-NoEOS','-NoNetwork',
            '-NoAnalytics','-NoEpicPortal','-NoSendAnalytics','-NoScreenMessages','-NoLogTimes','-forcelogflush',
            '-DisablePlugins=RuntimeTelemetry,StudioTelemetry,EditorTelemetry,HttpInsights,OnlineSubsystemEOS,EOSShared,EOSVoiceChat,ModelContextProtocol',
            '-ini:Engine:[HTTP]:bEnableHttp=False,[HTTP]:bUseNullHttp=True',
            ('-UserDir="'+$path+'"'),('-abslog="'+$log+'"'),'-ExecCmds="Input.+key W,csvprofile frames=300"')
        if($MobilePreview){$flags+='-FrontierMobileQA'}
        $before=Get-Date
        $proc=Start-Process -FilePath $exe -WorkingDirectory (Split-Path -Parent $exe) -ArgumentList $flags -WindowStyle Hidden -PassThru
        $peak=0L
        while(!$proc.WaitForExit(160)){
            if(((Get-Date)-$before).TotalSeconds -gt 150){$proc.Kill();throw "Timeout at $id"}
            if(!$proc.HasExited){$proc.Refresh();$peak=[Math]::Max($peak,$proc.PeakWorkingSet64)}
        }
        $report=[IO.File]::ReadAllText($log)
        if($proc.ExitCode -ne 0 -or $report -match '(?m)^Log\w+: Error: |Fatal error:|Ensure condition failed|TravelFailure' -or
           !$report.Contains("FRONTIER_PROFILE mobile=$([int]$MobilePreview.IsPresent) quality=") -or
           !$report.Contains("FRONTIER_FRAME n=285 map=$id role=$Pilot ")){throw "Failed capture. Check $log"}
        $csv=Get-ChildItem "$path\Saved\Profiling\CSV" -Filter '*.csv' -File | Where-Object {$_.LastWriteTime -ge $before} | Sort-Object LastWriteTime | Select-Object -Last 1
        if(!$csv){throw "No profiler samples. Check $log"}
        $lines=[IO.File]::ReadAllLines($csv.FullName)
        if($lines.Length -lt 291){throw "Short CSV $($csv.Name)"}
        $fields=$lines[0].Split(',')
        $keys=[ordered]@{FrameTime='Frame';GameThreadTime='Game';RenderThreadTime='Render';GPUTime='GPU';'RHI/DrawCalls'='Draws';'GPUMem/LocalUsedMB'='VRAM'}
        $table=foreach($line in $lines[51..290]){,$line.Split(',')}
        $summary=[ordered]@{Policy=$layout;Map=$id;Class=$Pilot;Pass=$rep;Frames=$table.Count;PeakMiB=[Math]::Round($peak/1MB,1)}
        foreach($key in $keys.Keys){
            $idx=[array]::IndexOf($fields,$key)
            if($idx -lt 0){Write-Warning "Unavailable counter $key";continue}
            $values=@($table|ForEach-Object {[double]$_[$idx]}|Sort-Object)
            $summary[$keys[$key]+'Median']=[Math]::Round(($values[119]+$values[120])*.5,3)
            $summary[$keys[$key]+'P95']=[Math]::Round($values[227],3)
        }
        if($summary.FrameMedian -le 0){throw 'No frame timing'}
        $record=[pscustomobject]$summary
        $record|Export-Csv (Join-Path $path 'Stats.csv')
        $record
    }
}
