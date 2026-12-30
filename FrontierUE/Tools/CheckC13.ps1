#Requires -Version 7.0
# Create a disposable in-memory directory for one local UE interoperability run.
param([string]$Engine="$env:USERPROFILE\Epic Games\UE_5.9\Engine",[string]$Root)
$ErrorActionPreference='Stop'
$u=Split-Path -Parent $PSScriptRoot
$project=Join-Path $u 'Frontier.uproject'
$editor=Join-Path $Engine 'Binaries\Win64\UnrealEditor-Cmd.exe'
$python=Join-Path $Engine 'Binaries\ThirdParty\Python3\3.13\Win64\python.exe'
if(!$Root){$Root=Join-Path $u ('Saved\WindowsQA\C13-'+(Get-Date -Format yyyyMMdd-HHmmss))}
$job=[IO.Directory]::CreateDirectory($Root).FullName
. "$PSScriptRoot\FrontierPreview.ps1"
$server=Join-Path $PSScriptRoot 'C13\server.py'
if(Test-Path "$job\port.txt"){throw 'Choose a new test folder'}
$lab=Start-Process -FilePath $python -ArgumentList "-B -E -s -u ""$server"" --port 0" -WorkingDirectory (Split-Path $server) -PassThru -WindowStyle Hidden -RedirectStandardOutput "$job\port.txt" -RedirectStandardError "$job\service.log"
try{
    $until=[DateTime]::UtcNow.AddSeconds(45)
    do{
        if($lab.HasExited -or [DateTime]::UtcNow -gt $until){throw "No C13 service, see $job\service.log"}
        Start-Sleep -Milliseconds 200
        $ready=Get-Content -LiteralPath "$job\port.txt" -First 1
    }until($ready -and $ready -match '^PORT=(\d+)$')
    $port=[int]$Matches[1]
    if($port -lt 1024 -or $port -gt 65535){throw 'Invalid port'}
    $args13='/Game/Maps/RedArsenal -FrontierMenuTest -NullRHI -ExecCmds="Automation RunTests Frontier.C13;Quit" -TestExit="Automation Test Queue Empty" -FrontierC13Port='+$port
    Invoke-FrontierPreview 'directory' $args13 240 30 1280 720
    $log=Get-Content -LiteralPath "$job\directory\test.log" -Raw
    if($log -notmatch 'FRONTIER_C13 PASS requests=21 accounts=4 seats=3' -or
       $log -notmatch 'Result=\{Success\}.*Frontier.C13.LocalDirectory\}' -or
       $log -match 'Log\w+: Error:|Fatal error|Ensure condition failed|Bearer |"token"\s*:|"key"\s*:' ){
        throw 'C13 failed or sensitive data in log'
    }
    'UE C13 PASS'
}finally{
    if(!$lab.HasExited){$lab.Kill();$lab.WaitForExit()}
    $lab.Dispose()
}
