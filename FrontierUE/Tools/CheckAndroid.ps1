# Offline, read-only validation of the self-contained Frontier ARM64 APK.
[CmdletBinding()]
param(
    [Parameter(Mandatory=$true)][string]$Apk,
    [string]$Sdk=$env:ANDROID_HOME,
    [string]$ExpectedPackage='com.kirlingm.frontier',
    # For a fresh, trusted local build, also verify media against the source files.
    [string]$UnrealRoot,
    [ValidateRange(1,2100000000)][int]$ExpectedVersionCode,
    [ValidateNotNullOrEmpty()][string]$ExpectedVersionName,
    [switch]$RequireRelief
)
$ErrorActionPreference='Stop'
$root=Split-Path -Parent $PSScriptRoot
$tracks=@(1..10 | ForEach-Object { 'Music/{0:00}.bin' -f $_ })
$cards=@('Modes/Pvp1.jpg','Modes/Pvp2.jpg','Modes/Pvp3.jpg','Modes/Pve.jpg')
if ($RequireRelief) { $cards+=@('Modes/HangarDawn.jpg','Modes/Frontline.jpg') }
if ($ExpectedVersionCode -ge 11) { $cards+=@('Campaign','Squad','Survival','Duel','Battle','Port11','Port12','Port13') | ForEach-Object { "Modes/$_.jpg" } }
$fauna=@('Fauna/Field.bin','Fauna/Guide.bin') + @(0..47 | ForEach-Object { 'Fauna/{0:00}.bin' -f $_ })
$cast=@(0..5 | ForEach-Object { "CastPL$_.bin"; "CastEN$_.bin" })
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
$manifest=@($badging | Where-Object { $_ -cmatch '^package: ' })
if ($manifest.Count -ne 1) { throw 'Expected a single package declaration.' }
if ($PSBoundParameters.ContainsKey('ExpectedVersionCode') -and
    [regex]::Match($manifest[0]," versionCode='(\d+)'").Groups[1].Value -cne [string]$ExpectedVersionCode) {
    throw "Android versionCode does not match $ExpectedVersionCode."
}
if ($PSBoundParameters.ContainsKey('ExpectedVersionName') -and
    [regex]::Match($manifest[0]," versionName='([^']+)'").Groups[1].Value -cne $ExpectedVersionName) {
    throw "Android versionName does not match $ExpectedVersionName."
}
# Keep the offline checker usable on the previous signed installer as well.
$signal=@()
if ([int]([regex]::Match($manifest[0]," versionCode='([0-9]+)'").Groups[1].Value) -ge 10) {
    $signal=@('Campaign.json','VoyageRoutes.bin')+@(17..21 | ForEach-Object {"Colony$_.bin","RadioEN$_.bin"})
}
$orbitArt=@()
if ([int]([regex]::Match($manifest[0]," versionCode='([0-9]+)'").Groups[1].Value) -ge 9) {
    $orbitArt=@('Insignia.png','Kepler.png','Pelagos.png','Chest.wav')
}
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
function Test-FrontierUniqueEntries([IO.Compression.ZipArchive]$Archive) {
    $seen=[Collections.Generic.HashSet[string]]::new([StringComparer]::Ordinal)
    foreach ($entry in $Archive.Entries) {
        if (!$seen.Add($entry.FullName)) { throw "Repeated archive path: $($entry.FullName)" }
    }
}

function Test-FrontierAssetIndex([string]$ListFile) {
    # Match the full, case-sensitive UFS paths. Music and Fauna share basenames.
    $paths=[Collections.Generic.HashSet[string]]::new([StringComparer]::Ordinal)
    foreach ($line in [IO.File]::ReadAllLines($ListFile)) {
        if ($line -notmatch 'LogPakFile: Display: "Frontier/Content/FrontierData/([^"]+)" offset:') { continue }
        $relative=$Matches[1]
        if ($relative -in 'Creatures.bin','CreatureCards.bin') { throw "Obsolete file in Android PAK: $relative" }
        if (!$paths.Add($relative)) { throw "Repeated Android PAK path: $relative" }
    }
    foreach ($relative in $tracks+$cards+$fauna+$cast+$orbitArt+$signal) {
        if (!$paths.Contains($relative)) { throw "Missing or misnamed Android asset: $relative" }
    }
}

function Test-FrontierOfflineMedia([IO.Compression.ZipArchive]$Archive) {
    # Only open our own staged PAK with UnrealPak. Never extract paths from
    # an arbitrary APK supplied to the stand-alone checker.
    $name='Frontier/Content/Paks/Frontier-Android_ETC2.pak'
    $pak=Join-Path $root "Saved\StagedBuilds\Android_ETC2\$name"
    $entries=@($Archive.Entries | Where-Object { $_.FullName -ceq $name })
    if ($entries.Count -ne 1) { throw "Expected one embedded $name" }
    $stream=$entries[0].Open()
    try { $embedded=(Get-FileHash -InputStream $stream -Algorithm SHA256).Hash }
    finally { $stream.Dispose() }
    if ($embedded -ne (Get-FileHash -LiteralPath $pak -Algorithm SHA256).Hash) {
        throw 'Staged and embedded Android archives differ.'
    }

    $program=Join-Path $UnrealRoot 'Engine\Binaries\Win64\UnrealPak.exe'
    $scratch=Join-Path $qa ('Media-' + [guid]::NewGuid().ToString('N').Substring(0,12))
    if (Test-Path -LiteralPath $scratch) { throw "Scratch folder already exists: $scratch" }
    [void][IO.Directory]::CreateDirectory($scratch)
    try {
        $listFile=Join-Path $scratch 'Index.log'
        & $program $pak -List "-abslog=$listFile" -unattended -NoP4 -NoSound -nosplash -NoAnalytics -NoEpicPortal -NoSendAnalytics '-ini:Engine:[HTTP]:bEnableHttp=False,[HTTP]:bUseNullHttp=True' | Out-Null
        if ($LASTEXITCODE) { throw 'UnrealPak could not list the staged Android package.' }
        Test-FrontierAssetIndex $listFile
        $kinds=@('Music','Modes','Fauna','Cast')
        if ($orbitArt) { $kinds+=@('Orbit','Cargo') }
        if ($signal) { $kinds+=@("Colony*.bin","VoyageRoutes.bin","Campaign.json","RadioEN*.bin") }
        foreach ($kind in $kinds) {
            $pattern=if ($kind -eq 'Cast') { 'Cast*.bin' } elseif ($kind -eq 'Cargo') { 'Chest.wav' } elseif ($kind -eq 'Orbit') { '*.png' } elseif ($kind -like "*.*") { $kind } else { "$kind/*" }
            & $program $pak -Extract $scratch "-Filter=*FrontierData/$pattern" "-abslog=$qa\Inspect-$($kind.Replace([string]'*','All')).log" -unattended -NoP4 -NoSound -nosplash -NoAnalytics -NoEpicPortal -NoSendAnalytics '-ini:Engine:[HTTP]:bEnableHttp=False,[HTTP]:bUseNullHttp=True' | Out-Null
            if ($LASTEXITCODE) { throw "UnrealPak could not extract $kind." }
        }
        $distinct=@{}
        foreach ($relative in $tracks+$cards+$fauna+$cast+$orbitArt+$signal) {
            $inputFile=Join-Path $root "Content\FrontierData\$relative"
            $outputFile=Join-Path $scratch "Frontier\Content\FrontierData\$relative"
            $hash=(Get-FileHash -LiteralPath $outputFile -Algorithm SHA256).Hash
            if ((Get-Item -LiteralPath $outputFile).Length -le 0 -or
                $hash -ne (Get-FileHash -LiteralPath $inputFile -Algorithm SHA256).Hash) {
                throw "Empty or stale Android asset: $relative"
            }
            if ($distinct.ContainsKey($hash)) { throw "Duplicate Android assets: $relative and $($distinct[$hash])" }
            $distinct[$hash]=$relative
        }
        if ($signal) { Write-Output "PASS Signal campaign, survey, five radio banks and five FCO5 files byte-matched." }
        Write-Output "PASS Offline APK media: $($tracks.Count) songs, $($cards.Count) menu images, all distinct and byte-matched."
        Write-Output "PASS Offline APK fauna: $($fauna.Count) exact paths and byte matches, no legacy creature bundles."
        Write-Output "PASS Offline APK voices: $($cast.Count) exact bilingual Cast bank paths and byte matches."
    } finally {
        $actual=(Resolve-Path -LiteralPath $scratch).Path
        if ($actual -ne [IO.Path]::GetFullPath($scratch) -or
            (Split-Path -Parent $actual) -ne (Resolve-Path -LiteralPath $qa).Path -or
            (Split-Path -Leaf $actual) -notmatch '^Media-[0-9a-f]{12}$' -or
            ((Get-Item -LiteralPath $actual).Attributes -band [IO.FileAttributes]::ReparsePoint) -or
            (Get-ChildItem -LiteralPath $actual -Recurse -Force -Attributes ReparsePoint)) {
            throw 'Unexpected scratch path. Inspect the AndroidQA folder.'
        }
        Remove-Item -LiteralPath $actual -Recurse -Force
    }
}

function Test-FrontierPayload([IO.Compression.ZipArchive]$Archive) {
    Test-FrontierUniqueEntries $Archive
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
               'Media.json','ColonyRoutes.bin','Kestrel.bin','RigWeapons.bin')
    if ($signal) {
        $pending+=@($signal | Where-Object {$_ -ne "Campaign.json"})
        $pending+=@('M_Voyage.uasset','M_VoyageIon.uasset','T_Patina.uasset','T_Quench.uasset')
        $pending+=@(17..21 | ForEach-Object {"T_Voyage$_.uasset"})
    }
    if ($ExpectedVersionCode -ge 12) {
        $pending+=@('T_FrontierSeepage.uasset','T_FrontierAbrasion.uasset','M_StationWear.uasset',
            'M_Vanguard.uasset','M_Lifeline.uasset','M_Relay.uasset','M_Bulwark.uasset','M_Pathfinder.uasset',
            'M_DeckDetail.uasset','M_DockFloor.uasset','M_Ship.uasset','M_FieldPlate.uasset','M_BreachCeramic.uasset')
    }
    $pending+=@(2..15 | ForEach-Object { 'Colony{0:00}.bin' -f $_ })
    $pending+=@(1..16 | ForEach-Object { 'RadioEN{0:00}.bin' -f $_ })
    $pending+=@(0..5 | ForEach-Object { "PilotPL$_.bin"; "PilotEN$_.bin" })
    $pending+=$cast
    if ($orbitArt) { $pending+=$orbitArt }
    if ($RequireRelief) {
        $pending+=@(& "$PSScriptRoot\BuildRelief.ps1" -ListPackages)
    }
    $pending+='Gunshots.bin'
    $mediaNames=@($tracks+$cards+$fauna | ForEach-Object { [IO.Path]::GetFileName($_) } | Sort-Object -Unique)
    $pending+=$mediaNames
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
                $pending=@($pending | Where-Object {
                    if ($_ -in $mediaNames) {
                        # The UE 5.9 development PAK stores separate directory and
                        # length-prefixed UTF-8 filenames. A bare substring "01.bin"
                        # would incorrectly pass for a voice file "RadioEN01.bin".
                        $prefix=[Text.Encoding]::ASCII.GetString([BitConverter]::GetBytes([int]$_.Length))
                        $chunk.IndexOf(($prefix+$_),[StringComparison]::OrdinalIgnoreCase) -lt 0
                    } else {
                        $chunk.IndexOf($_,[StringComparison]::OrdinalIgnoreCase) -lt 0
                    }
                })
                $tail=$chunk.Substring([Math]::Max(0,$chunk.Length-32))
            }
        } finally { $stream.Dispose() }
    }
    if ($pending.Count) { throw "Required names not confirmed in UE development containers: $($pending -join ', ')" }
    else { Write-Output "Found all $expectedCount distinct campaign, audio, fauna, mode art and font filenames in embedded content." }
    if ($UnrealRoot) { Test-FrontierOfflineMedia $Archive }
    else { Write-Output 'Filename hints only. Supply -UnrealRoot on the build machine to verify exact media, fauna and voice paths and bytes.' }
    Write-Output "OBB files=$($files.Count) PAK/UTOC containers=$($indices.Count)"
}

$zip=[IO.Compression.ZipFile]::OpenRead($Apk)
try {
    Test-FrontierUniqueEntries $zip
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
