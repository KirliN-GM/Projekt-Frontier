# Windows Development build with the mobile rendering budget. Uses a private
# UE UserDir, never an editor, phone, network or the regular player profile.
[CmdletBinding()]
param([string]$Package,[string]$Output,[ValidateRange(1,21)][ValidateScript({$_ -ne 16})][int[]]$Maps=(1..15)+(17..21),
      [switch]$Desktop,[switch]$Flights)
$ErrorActionPreference='Stop'
$root=Split-Path -Parent $PSScriptRoot
if (!$Package){$Package=Join-Path $root 'Builds\Windows'}
if (!$Output){$Output=Join-Path $root ('Saved\WindowsQA\Skies'+$(if($Desktop){'Desktop'}else{'Mobile'}))}
$exe=Join-Path $Package 'Frontier\Binaries\Win64\Frontier.exe'
if (!(Test-Path -LiteralPath $exe -PathType Leaf)){throw "Missing $exe"}
if (!(Get-ChildItem -LiteralPath (Join-Path $Package 'Frontier\Content\Paks') -Filter '*.pak' -File)){throw 'Missing Windows content'}
$Output=[IO.Directory]::CreateDirectory($Output).FullName
$exe=(Resolve-Path -LiteralPath $exe).Path
$campaign=(Get-Content -LiteralPath (Join-Path $root 'Content\FrontierData\Campaign.json') -Raw -Encoding UTF8|ConvertFrom-Json).maps
$ini='-ini:Engine:[HTTP]:bEnableHttp=False,[HTTP]:bUseNullHttp=True'
$common=@('-unattended','-nosplash','-NoSound','-benchmark','-fps=30','-windowed','-RenderOffscreen',
    '-NoP4','-NoCrashDialog','-NoLoadingScreen','-NoCrashReportClient','-NoOnlineSubsystem','-NoEOS','-NoNetwork',
    '-NoAnalytics','-NoEpicPortal','-NoSendAnalytics','-NoScreenMessages','-NoLogTimes','-forcelogflush',
    '-DisablePlugins=RuntimeTelemetry,StudioTelemetry,EditorTelemetry,HttpInsights,OnlineSubsystemEOS,EOSShared,EOSVoiceChat,ModelContextProtocol',
    '-FrontierVerify','-FrontierSkyQA','-dx11','-seconds=15','-ResX=1280','-ResY=720','-NoVSync',('-UserDir="'+$Output+'"'))
if (!$Desktop){
    $ini+=',[/Script/Engine.Engine]:MediumFontName=/Engine/EngineFonts/Roboto.Roboto,[/Script/Engine.Engine]:SmallFontName=/Engine/EngineFonts/Roboto.Roboto'
    $common+='-FrontierMobileQA'
}
$common+=$ini
$cameras=@('SkyTop','SkyShoulder','SkyEyes','SkyUp')
if ($Flights){
    $common+=@('-FrontierFlightTest','-FrontierVisual')
    $cameras+=@('Drop0','DropWash','Drop1','Drop2','Drop3')
}
Add-Type -AssemblyName System.Drawing
# Compare the same camera at two instants. Ignore the HUD, joystick,
# markers, weapon and subtitle band. A changed screenshot hash alone
# would still pass if only a UI element animated over a frozen scene.
function Test-BridgeMotion([string] $Folder) {
    $a=[Drawing.Bitmap]::new((Join-Path $Folder 'Map1-BridgeA.png'))
    $b=[Drawing.Bitmap]::new((Join-Path $Folder 'Map1-BridgeB.png'))
    try {
        foreach ($r in @(@('NAV',182,315,408,389),@('SCAN',526,318,747,414),
                        @('LINK',995,342,1120,404),@('COMET',399,144,548,247),
                        @('NEBULA',967,133,1134,219))) {
            $changed=0
            for ($y=$r[2];$y -lt $r[4];$y+=2) {
                for ($x=$r[1];$x -lt $r[3];$x+=2) {
                    $p=$a.GetPixel($x,$y)
                    $q=$b.GetPixel($x,$y)
                    $delta=[Math]::Abs($p.R-$q.R)+[Math]::Abs($p.G-$q.G)+[Math]::Abs($p.B-$q.B)
                    if ($delta -gt 52) { $changed++ }
                }
            }
            if ($changed -lt 6) { throw "Frozen $($r[0]) in $Folder ($changed samples)" }
            Write-Output "PASS $($r[0]) changed_samples=$changed"
        }
    } finally { $a.Dispose(); $b.Dispose() }
}
$total=0
foreach($id in $Maps){
    $record=$campaign[$id-1]
    if ($record.id -ne $id -or $record.indoor -isnot [bool]){throw "Unknown campaign record $id"}
    $indoor=[int]$record.indoor
    $level=if ($id -eq 1){'MapOne'}else{'RedArsenal'}
    $log=Join-Path $Output "Canopy-$id.log"
    $flags=@("/Game/Maps/$($level)?Pilot=1?Mission=$($id)?Launch",('-abslog="'+$log+'"'))+$common
    $start=[DateTime]::UtcNow
    $run=Start-Process -FilePath $exe -WorkingDirectory (Split-Path -Parent $exe) -ArgumentList $flags -WindowStyle Hidden -PassThru
    if (!$run.WaitForExit(150000)){$run.Kill(); throw "Sky timeout $id"}
    $report=[IO.File]::ReadAllText($log)
    if ($run.ExitCode -ne 0 -or (Get-Item -LiteralPath $log).LastWriteTimeUtc -lt $start -or
        $report -match '(?m)^Log\w+: Error: |Fatal error:|Ensure condition failed|TravelFailure|FRONTIER_SKY FAIL|Failed to compile Material|Failed to find shader|Failed to find object.*(?:M_Dock|Widget3DPassThrough_Translucent)|FRONTIER_FLIGHT missing' -or
        $report -notmatch "FRONTIER_SKY PASS map=$id indoor=$indoor components=(\d+) triangles=(\d+)"){
        throw "Failed environment check on map $id. Check $log"
    }
    $components=[int]$Matches[1]
    $triangles=[int]$Matches[2]
    if ($Flights -and !$report.Contains("FRONTIER_FLIGHT END map=$id pickup=0 skipped=0")){
        throw "Landing did not complete on map $id in $log"
    }
    if ($Flights){
        $profileCheck=if($Desktop){'triangles=2744 fields=6 threads=5'}else{'triangles=1256 fields=6 threads=3'}
        if (!$report.Contains("FRONTIER_EXHAUST nozzles=4 $profileCheck batches=1")){
            throw "Incomplete engine geometry or missing exhaust material on map $id in $log"
        }
        $limit=if($Desktop){148}else{92}
        if ($report -notmatch "FRONTIER_DOWNWASH map=$id peak=(\d+) limit=$limit cleared_walk=1 departure=0\b" -or
            [int]$Matches[1] -lt 24 -or [int]$Matches[1] -gt $limit){
            throw "Dust missing, over budget or still active at the end of the walk on map $id in $log"
        }
    }
    if ((!$indoor -and $components -ne 8) -or ($indoor -and $components -lt 6) -or $triangles -lt 2000){
        throw "Incomplete geometry for map $id in $log"
    }
    $seen=@{}
    $views=$cameras
    if($id -eq 1){ $views+=@('BridgeA','BridgeB') }
    foreach ($camera in $views){
        $name="Map$id-$camera.png"
        $file=Join-Path $Output "Saved\Screenshots\Windows\$name"
        if (!$report.Contains("FRONTIER_VIEW $name") -or !(Test-Path -LiteralPath $file -PathType Leaf) -or
            (Get-Item -LiteralPath $file).LastWriteTimeUtc -lt $start -or (Get-Item -LiteralPath $file).Length -lt 4096){
            throw "Missing or stale render $file"
        }
        $digest=(Get-FileHash -LiteralPath $file).Hash
        if ($seen[$digest]){throw "Identical views $name and $($seen[$digest])"}
        $seen[$digest]=$name
        $image=[Drawing.Bitmap]::new($file)
        try {
            if ($image.Width -ne 1280 -or $image.Height -ne 720){throw "Wrong frame size $name"}
            $colors=@{}
            for($y=100;$y -lt 500;$y+=19){
                for($x=252;$x -lt 1028;$x+=23){$colors[$image.GetPixel($x,$y).ToArgb()]=$true}
            }
            if($colors.Count -lt 30){throw "Empty frame $name"}
        } finally {$image.Dispose()}
    }
    if ($id -eq 1) { Test-BridgeMotion (Join-Path $Output 'Saved\Screenshots\Windows') }
    $total+=$views.Count
    Write-Output "PASS map=$id indoor=$indoor components=$components triangles=$triangles captures=$($views.Count)"
}
Write-Output "Verified $($Maps.Count) maps with $total fresh renders under $Output"
