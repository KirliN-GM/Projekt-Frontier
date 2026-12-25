# Renders the real UE HUD. Run after Build.ps1 on Windows with a GPU.
[CmdletBinding()]
param(
    [string] $UnrealRoot = "$env:USERPROFILE\Epic Games\UE_5.9",
    [ValidateRange(640,3840)][int] $Width = 1280,
    [ValidateRange(360,2160)][int] $Height = 720,
    [ValidateRange(0,16)][int] $Scene = 0,
    [switch] $Measure,
    [switch] $MobilePreview,
    [ValidateSet('Before','After','Desktop','Mobile')][string] $Sample='After'
)
$ErrorActionPreference = 'Stop'
$root = Split-Path -Parent $PSScriptRoot
$log = Join-Path $root 'Saved\MenuQA.log'
$editor = Join-Path $UnrealRoot 'Engine\Binaries\Win64\UnrealEditor.exe'
if (!(Test-Path -LiteralPath "$root\Binaries\Win64\UnrealEditor-Frontier.dll")) { throw 'Compile FrontierEditor first.' }
[void][System.IO.Directory]::CreateDirectory("$root\Saved")
$flags = @(
    ('"' + $root + '\Frontier.uproject"'), '/Game/Maps/RedArsenal', '-game', '-FrontierMenuTest', '-DeckFlow',
    '-benchmark', '-fps=30', '-seconds=12', '-RenderOffscreen', '-windowed', "-ResX=$Width", "-ResY=$Height",
    '-dx11','-noraytracing','-NoLoadingScreen','-NoPython','-NoLiveCoding','-NoSound','-NoP4','-unattended',
    '-nosplash','-nopause','-NoCrashDialog','-NoZenAutoLaunch','-DDC-ForceMemoryCache','-NoAssetRegistryCache',
    '-NoEditorDomain','-NoAnalytics',
    '-ini:Engine:[HTTP]:bEnableHttp=False,[HTTP]:bUseNullHttp=True',
    '-DisablePlugins=Fab,EOSShared,MetaHumanSDK,EOSOverlayInputProvider,OnlineServicesEOS,OnlineServicesEOSGS,OnlineServicesEpicCommon,OnlineSubsystemEOS,SocketSubsystemEOS,EOSVoiceChat,EditorTelemetry,RuntimeTelemetry,StudioTelemetry,HttpInsights,AIAssistant,Bridge,LauncherChunkInstaller',
    '-NoNetwork','-NoEOS','-NoSendAnalytics','-NoEpicPortal','-NoOnlineSubsystem','-NoSourceControl','-NoCrashReportClient',
    '-NoRemoteShaderCompile','-NoSharedDDC','-NoXGE','-NoUBA','-NoAutoSDK',
    '-NoTurnkey','-Multiprocess','-NoLogTimes','-forcelogflush','-corelimit=4','-NoScreenMessages',
    '-DDC=(EnginePak=InstalledEnginePak,Local)', ('-abslog="' + $log + '"'),
    '-ini:EditorPerProjectUserSettings:[/Script/ModelContextProtocol.ModelContextProtocolSettings]:bAutoStartServer=False',
    '-ini:Engine:[DevOptions.Shaders]:bAllowAsynchronousShaderCompiling=False'
)
if ($MobilePreview) {
    # Validate the Android menu path on desktop without pretending to emulate its GPU.
    $flags += @('-FrontierMobileQA','-NoZenStore','-SkipZenStore','-NoZenService','-NoCrashReports',
        '-ini:Editor:[EditorDomain]:CookAttachmentsEnabled=False',
        '-ini:Engine:[/Script/Engine.Engine]:MediumFontName=/Engine/EngineFonts/Roboto.Roboto,[/Script/Engine.Engine]:SmallFontName=/Engine/EngineFonts/Roboto.Roboto')
}
if ($Scene -gt 0) {
    $hostLevel=if($Scene -eq 1){'MapOne'}else{'RedArsenal'}
    $pilot=($Scene-1)%6
    $log=if ($Measure){"$root\Saved\Profile-$Scene.log"}else{"$root\Saved\View-$Scene.log"}
    $flags = @($flags | Where-Object { $_ -notmatch '^-abslog|^/Game/Maps/|^-FrontierMenuTest|^-DeckFlow|^-seconds=' })
    $flags += @("/Game/Maps/${hostLevel}?Pilot=${pilot}?Mission=${Scene}?Launch",'-FrontierVerify',('-abslog="' + $log + '"'))
    # Place the travel URL directly after the project.
    $flags = @($flags[0],$flags[-3]) + $flags[1..($flags.Count-4)] + $flags[-2..-1]
    if ($Measure) {
        $flags += @('-FrontierProfile','-seconds=11','-ExecCmds="Input.+key W,csvprofile frames=240"','-NoVSync')
    } else {
        $flags += @('-FrontierTraverse','-FrontierVisual','-seconds=32')
    }
}
$cache = [Environment]::GetEnvironmentVariable('UE-LocalDataCachePath','Process')
try {
    [Environment]::SetEnvironmentVariable('UE-LocalDataCachePath',"$root\Saved\Cache",'Process')
    $started = Get-Date
    $process = Start-Process -FilePath $editor -ArgumentList $flags -WindowStyle Hidden -PassThru
    if (!$process.WaitForExit(240000)) {
        $process.Kill()
        throw "Menu test timed out. See $log"
    }
    if ($process.ExitCode -ne 0) { throw "Menu process failed with $($process.ExitCode). See $log" }
    $report = [IO.File]::ReadAllText($log)
    if ($report -match 'Failed to compile Material|Failed to compile .*Shader') { throw "Shader failure. See $log" }
    if ($Scene -gt 0) {
        if ($report -match '(?m)^Log\w+: Error: |Fatal error:|Ensure condition failed|TravelFailure|FRONTIER_CREATURE missing') { throw "Engine error on $Scene. See $log" }
        if ($Measure) {
            $mode = [int]$MobilePreview.IsPresent
            if (!$report.Contains("FRONTIER_PROFILE mobile=$mode quality=")) { throw "Graphics preset was not applied on map $Scene" }
            if (!$report.Contains("FRONTIER_FRAME n=210 map=$Scene ")) { throw "Short performance run on $Scene" }
            $csv=Get-ChildItem "$root\Saved\Profiling\CSV" -Filter 'Profile*.csv' | Where-Object { $_.LastWriteTime -ge $started } | Sort-Object LastWriteTime | Select-Object -Last 1
            if (!$csv) {throw 'No profiler samples'}
            # Several UE plugins register counters of the same name. Select unique column indices.
            $raw=Get-Content $csv.FullName -TotalCount 236
            $names=$raw[0].Split(',')
            $wanted=@('FrameTime','GameThreadTime','RenderThreadTime','GPUTime','RHI/DrawCalls','GPUMem/LocalUsedMB')
            $keys=foreach($name in $wanted){$i=[array]::IndexOf($names,$name); if($i -lt 0){throw "Missing $name"}; $i}
            $rows=foreach($row in $raw[56..235]){
                $cells=$row.Split(',')
                $out=[ordered]@{}
                foreach($i in $keys){$out[$names[$i]]=[double]$cells[$i]}
                [pscustomobject]$out
            }
            if ($rows.Count -ne 180 -or !$rows[-1].FrameTime) {throw "Invalid or incomplete profile $($csv.FullName)"}
            $rows | Export-Csv "$root\Saved\$Sample-$Scene.csv"
            Write-Output "PASS $Sample $Scene"
            return
        }
        foreach ($needle in @("FRONTIER_TRAVERSE PASS map=$Scene ","FRONTIER_FLIGHT END map=$Scene pickup=0","FRONTIER_FLIGHT END map=$Scene pickup=1","FRONTIER_CAMERA PASS map=$Scene ")) {
            if (!$report.Contains($needle)) { throw "Missing $needle. See $log" }
        }
        $shots=@(Get-ChildItem "$root\Saved\Screenshots\WindowsEditor" -Filter "Map$Scene-*.png" | Where-Object {$_.LastWriteTime -ge $started -and $_.Length -gt 0})
        if ($shots.Count -lt 12) { throw "Only $($shots.Count) frames on $Scene" }
        Write-Output "PASS visual map=$Scene captures=$($shots.Count)"
        return
    }
    if ($report -notmatch 'FRONTIER_MENU_TEST PASS' -or
        $report -match '(?m)^Log\w+: Error: |Fatal error:|Ensure condition failed|TravelFailure|FRONTIER_MENU_TEST FAIL') {
        throw "Menu flow failed. See $log"
    }
    $shots = @(Get-ChildItem -LiteralPath "$root\Saved\Screenshots\WindowsEditor" -Filter 'ScreenShot*.png' -File |
        Where-Object { $_.LastWriteTime -ge $started -and $_.Length -gt 0 } | Sort-Object Name)
    if ($shots.Count -ne 41) { throw "Expected 41 screenshots, got $($shots.Count). See $log" }
    if ($report -match 'FRONTIER_SURFACE missing|Failed to compile Material|FRONTIER_MENU_TEST FAIL'){throw "Check character preview in $log"}
    if ($MobilePreview -and ([regex]::Matches($report,'FRONTIER_MOBILE_VIEW ').Count -ne 41)) {
        throw 'Missing mobile font or backdrop checks.'
    }
    Write-Output "PASS Frontier menu $Width x $Height mobilePreview=$MobilePreview"
    $shots | ForEach-Object { Write-Output $_.FullName }
} finally {
    [Environment]::SetEnvironmentVariable('UE-LocalDataCachePath',$cache,'Process')
}
