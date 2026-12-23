# Offline, read-only validation of the self-contained Frontier ARM64 APK.
[CmdletBinding()]
param(
    [Parameter(Mandatory=$true)][string]$Apk,
    [string]$Sdk=$env:ANDROID_HOME,
    [string]$ExpectedPackage='com.kirlingm.frontier'
)
$ErrorActionPreference='Stop'
if (!(Test-Path -LiteralPath $Apk -PathType Leaf)) { throw "APK not found: $Apk" }
$Apk=(Get-Item -LiteralPath $Apk).FullName
if (!$Sdk) { throw 'Specify -Sdk or set ANDROID_HOME.' }
$tools=Join-Path $Sdk 'build-tools\36.0.0'
$java=if ($env:JAVA_HOME) { Join-Path $env:JAVA_HOME 'bin\java.exe' }
      elseif (Test-Path -LiteralPath "$Sdk\..\OpenJDK\bin\java.exe") { "$Sdk\..\OpenJDK\bin\java.exe" }
      else { (Get-Command java.exe -CommandType Application | Select-Object -First 1).Source }
foreach ($file in $java,"$tools\aapt.exe","$tools\lib\apksigner.jar","$tools\zipalign.exe") {
    if (!(Test-Path -LiteralPath $file -PathType Leaf)) { throw "Missing Android tool: $file" }
}

$badging=& "$tools\aapt.exe" dump badging $Apk
if ($LASTEXITCODE -ne 0) { throw "aapt could not read $Apk" }
$package=[regex]::Match(($badging -join [Environment]::NewLine),"(?m)^package: name='([^']+)'").Groups[1].Value
if (!$package -or $package -cne $ExpectedPackage) { throw "Expected $ExpectedPackage, got '$package'." }
if (!($badging -match "^launchable-activity: name='[^']+'")) { throw 'Missing launcher activity.' }
if (!($badging -match "^targetSdkVersion:'36'")) { throw 'Unexpected target SDK. Expected API 36.' }
if (!($badging -match "^native-code:.*'arm64-v8a'")) { throw 'No arm64-v8a support in package.' }
$badging | Where-Object { $_ -match '^(package|sdkVersion|targetSdkVersion|launchable-activity|native-code):' }
& $java -jar "$tools\lib\apksigner.jar" verify --verbose $Apk
if ($LASTEXITCODE -ne 0) { throw 'apksigner verification failed.' }
& "$tools\zipalign.exe" -c -P 16 4 $Apk
if ($LASTEXITCODE -ne 0) { throw 'zipalign check failed (16 KB native pages, 4-byte alignment).' }

Add-Type -AssemblyName System.IO.Compression
Add-Type -AssemblyName System.IO.Compression.FileSystem
function Test-FrontierPayload([IO.Compression.ZipArchive]$Archive) {
    $files=@($Archive.Entries | Where-Object { $_.Length -gt 0 })
    $names=@($files.FullName)
    $indices=@($files | Where-Object { $_.FullName -match '\.(pak|utoc)$' })
    foreach ($index in $indices) {
        if ($index.FullName -match '\.utoc$' -and $names -notcontains ($index.FullName -replace '\.utoc$','.ucas')) {
            throw "Missing IoStore data for $($index.FullName)"
        }
    }

    # UE development builds normally leave filenames visible in PAK and IoStore
    # directory indices. These hints are not a substitute for loading each level.
    $pending=@('Campaign.json','MapOne.umap','RedArsenal.umap','Arsenal.json','MapOne.json','Pilots.json',
               'Media.json','ColonyRoutes.bin','CreatureCards.bin','Creatures.bin','Kestrel.bin','RigWeapons.bin')
    $pending+=@(2..15 | ForEach-Object { 'Colony{0:00}.bin' -f $_ })
    $pending+=@(1..16 | ForEach-Object { 'RadioEN{0:00}.bin' -f $_ })
    $pending+=@(0..4 | ForEach-Object { "PilotPL$_.bin"; "PilotEN$_.bin" })
    $pending+=@('RobotoRegular.ufont','RobotoBold.ufont','Roboto.uasset')
    $expectedCount=$pending.Count
    $pending=@($pending | Where-Object { $names -notcontains $_ -and !($names -like "*/$_") })
    if (!$indices.Count -and $pending.Count) { throw "No UE containers or complete loose content in OBB." }
    $buffer=New-Object 'byte[]' (1MB)
    foreach ($index in $indices) {
        if (!$pending.Count) { break }
        $stream=$index.Open()
        try {
            $tail=''
            while ($pending.Count -and ($n=$stream.Read($buffer,0,$buffer.Length)) -gt 0) {
                $chunk=$tail+[Text.Encoding]::ASCII.GetString($buffer,0,$n)
                $pending=@($pending | Where-Object { $chunk.IndexOf($_,[StringComparison]::OrdinalIgnoreCase) -lt 0 })
                $tail=$chunk.Substring([Math]::Max(0,$chunk.Length-32))
            }
        } finally { $stream.Dispose() }
    }
    if ($pending.Count) { throw "Required names not confirmed in UE development containers: $($pending -join ', ')" }
    else { Write-Output "Found all $expectedCount required map, campaign, pilot voice and font filenames in embedded content." }
    Write-Output "OBB files=$($files.Count) PAK/UTOC containers=$($indices.Count)"
}

$zip=[IO.Compression.ZipFile]::OpenRead($Apk)
try {
    foreach ($name in 'AndroidManifest.xml','classes.dex','lib/arm64-v8a/libUnreal.so','assets/main.obb.png') {
        $entries=@($zip.Entries | Where-Object { $_.FullName -ceq $name })
        if ($entries.Count -ne 1 -or $entries[0].Length -le 0) { throw "Missing, empty or duplicate entry: $name" }
    }
    $obb=$zip.GetEntry('assets/main.obb.png')
    if ($obb.CompressedLength -ne $obb.Length) { throw 'Embedded OBB must be stored uncompressed.' }
    # Use a seekable scratch file to avoid expanding the entire OBB into RAM.
    $qa=Join-Path (Split-Path -Parent $PSScriptRoot) 'Saved\AndroidQA'
    [void][IO.Directory]::CreateDirectory($qa)
    $temp=[IO.FileStream]::new((Join-Path $qa ([IO.Path]::GetRandomFileName())),[IO.FileMode]::CreateNew,
        [IO.FileAccess]::ReadWrite,[IO.FileShare]::None,65536,[IO.FileOptions]::DeleteOnClose)
    try {
        $source=$obb.Open()
        try { $source.CopyTo($temp) } finally { $source.Dispose() }
        $temp.Position=0
        $content=[IO.Compression.ZipArchive]::new($temp,[IO.Compression.ZipArchiveMode]::Read,$true)
        try { Test-FrontierPayload $content } finally { $content.Dispose() }
    } finally { $temp.Dispose() }
} finally { $zip.Dispose() }
Write-Output "PASS Android APK static checks: $package ARM64, signature, alignment, embedded OBB. No device launch."
Write-Output "SHA256 $((Get-FileHash -LiteralPath $Apk -Algorithm SHA256).Hash)"
