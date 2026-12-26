# Windows Development. Three independent processes per fault, one unique QA directory.
[CmdletBinding()]
param(
    [string]$Package,
    [string]$Output,
    [ValidateSet('Primary','Journal')][string[]]$Faults=@('Primary','Journal')
)
$ErrorActionPreference='Stop'
$root=Split-Path -Parent $PSScriptRoot
if (!$Package) {$Package=Join-Path $root 'Builds\Windows'}
if (!$Output) {$Output=Join-Path $root 'Saved\WindowsQA\Coop\CareerA6\Restart'}
$Package=$ExecutionContext.SessionState.Path.GetUnresolvedProviderPathFromPSPath($Package)
$Output=$ExecutionContext.SessionState.Path.GetUnresolvedProviderPathFromPSPath($Output)
$exe=Join-Path $Package 'Frontier\Binaries\Win64\Frontier.exe'
if (!(Test-Path -LiteralPath $exe -PathType Leaf)) {throw "Missing $exe"}
if (!$Faults.Count) {throw 'Expected at least one restart scenario'}
$common=@('/Game/Maps/RedArsenal?Launch','-dx11','-windowed','-RenderOffscreen','-benchmark','-fps=30',
    '-NoSound','-FrontierMobileQA','-unattended','-nosplash','-NoP4','-NoCrashDialog','-NoLoadingScreen',
    '-NoCrashReportClient','-NoOnlineSubsystem','-NoEOS','-NoNetwork','-NoAnalytics','-NoEpicPortal',
    '-NoSendAnalytics','-NoScreenMessages','-NoLogTimes','-forcelogflush','-FrontierVerify','-NoVSync',
    '-DisablePlugins=RuntimeTelemetry,StudioTelemetry,EditorTelemetry,HttpInsights,OnlineSubsystemEOS,EOSShared,EOSVoiceChat,ModelContextProtocol',
    '-ini:Engine:[HTTP]:bEnableHttp=False,[HTTP]:bUseNullHttp=True','-ResX=640','-ResY=360',
    '-ExecCmds="Automation RunTests Frontier.Save.Restart;Quit"','-TestExit="Automation Test Queue Empty"')
foreach ($key in $Faults) {
    $fault=if ($key -eq 'Primary') {'Primary'} else {'Journal'}
    $id=[guid]::NewGuid().ToString('N').ToUpperInvariant()
    $out=Join-Path $Output $id
    if (Test-Path -LiteralPath $out) {throw 'Refusing to reuse a QA profile'}
    [void][IO.Directory]::CreateDirectory($out)
    $prefix=Join-Path $out "Saved\SaveGames\QA6_$id"
    $previous=''
    foreach ($step in 1,2,3) {
        $log=Join-Path $out "Restart-$step.log"
        $flags=$common+@(('-UserDir="'+$out+'"'),('-abslog="'+$log+'"'),"-FrontierRestartId=$id",
            "-FrontierRestartFault=$fault","-FrontierRestartStep=$step")
        $run=Start-Process -FilePath $exe -WorkingDirectory (Split-Path -Parent $exe) -ArgumentList $flags -WindowStyle Hidden -PassThru
        if (!$run.WaitForExit(180000)) { $run.Kill(); $run.WaitForExit(); throw "Timeout at step $step. Check $log" }
        if ($run.ExitCode -ne 0 -or !(Test-Path -LiteralPath $log -PathType Leaf)) {throw "Exit $($run.ExitCode). Check $log"}
        $body=[IO.File]::ReadAllText($log)
        $problem=[regex]::Match($body,'(?im)^Log\w+: (?:Error|Fatal):.*|Fatal error:|Ensure condition failed|TravelFailure|FRONTIER_\w+ FAIL\b.*|Result=\{Fail|Failed to compile Material|Failed to find shader')
        if ($problem.Success) {throw "Failure $($problem.Value) in $log"}
        $proof=[regex]::Matches($body,"FRONTIER_RESTART PASS step=$step fault=$fault revision=$($step+3) start=([0-9A-F]{8}) end=([0-9A-F]{8})")
        if ($proof.Count -ne 1 -or [regex]::Matches($body,'Result=\{Success\} Name=\{Restart\} Path=\{Frontier\.Save\.Restart\}').Count -ne 1) {
            throw "Missing or duplicate restart results in $log"
        }
        if ($step -gt 1 -and $proof[0].Groups[1].Value -cne $previous) {throw "Inventory changed between processes. Check $log"}
        $previous=$proof[0].Groups[2].Value
        $primary=$prefix+'_A.sav'
        $other=$prefix+'_B.sav'
        $mirror=$prefix+'_Journal.sav'
        if ($step -eq 1) {
            if (!(Test-Path -LiteralPath $primary) -or (Get-FileHash -LiteralPath $other).Hash -ne (Get-FileHash -LiteralPath $mirror).Hash) {
                throw "Missing verified career in $out"
            }
        } elseif ($step -eq 2) {
            $damaged=if ($fault -eq 'Primary') {$primary} else {$mirror}
            $intact=if ($fault -eq 'Primary') {$mirror} else {$primary}
            if ((Get-Item -LiteralPath $damaged).Length -ne 3 -or (Get-Item -LiteralPath $intact).Length -lt 12) {
                throw "Unexpected replica damage in $out"
            }
        } elseif (Test-Path -LiteralPath @($primary,$other,$mirror) | Where-Object {$_}) {
            throw "QA slots not cleared in $out"
        }
        Write-Output "PASS $fault Step $step PID $($run.Id) $($proof[0].Value)"
    }
}
