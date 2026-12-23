# Smoke test on one authorized ARM64 device. Leaves the game installed and running.
# No replacement unless the caller explicitly pins the previous APK's hash.
# No uninstall, permission grants, force-stop, data wipe or logcat.
[CmdletBinding(SupportsShouldProcess=$true)]
param(
    [string]$Apk=(Join-Path (Split-Path -Parent $PSScriptRoot) 'Builds\Android\Frontier.apk'),
    [string]$Sdk,
    [string]$Serial,
    [ValidatePattern('\A[0-9a-fA-F]{64}\z')][string]$UpdateFromSha256,
    [ValidateRange(5,300)][int]$ObserveSeconds=30,
    [ValidatePattern('\A[A-Za-z][A-Za-z0-9_]*(\.[A-Za-z][A-Za-z0-9_]*)+\z')]
    [string]$ExpectedPackage='com.kirlingm.frontier'
)
$ErrorActionPreference='Stop'
$PSNativeCommandUseErrorActionPreference=$false
$qa=Join-Path (Split-Path -Parent $PSScriptRoot) 'Saved\AndroidQA'
if (Test-Path -LiteralPath "$qa\Toolchain.json" -PathType Leaf) {
    $paths=Get-Content -LiteralPath "$qa\Toolchain.json" -Raw | ConvertFrom-Json
    if (!$Sdk) { $Sdk=$paths.Sdk }
    if ($paths.Java) { $env:JAVA_HOME=$paths.Java }
}
if (!$Sdk) { $Sdk=$env:ANDROID_HOME }
if (!$Sdk) { $Sdk="$qa\Sdk" }
$adb=Join-Path $Sdk 'platform-tools\adb.exe'
if (!(Test-Path -LiteralPath $adb -PathType Leaf)) { throw 'ADB missing. Supply -Sdk with Android platform-tools.' }

function Select-FrontierDevice([string[]]$Lines,[string]$Selector) {
    $rows=@(foreach ($line in $Lines) {
        if ($line -match '^(\S+)\s+(\S+)' -and $line -notmatch '^(List of devices attached|\*)') {
            [pscustomobject]@{ Id=$Matches[1]; State=$Matches[2] }
        }
    })
    if (!$rows.Count) { throw 'No Android device reported by ADB.' }
    if ($Selector) { $rows=@($rows | Where-Object { $_.Id -ceq $Selector }) }
    if ($rows.Count -ne 1) { throw 'Select exactly one connected Android device with -Serial.' }
    if ($rows[0].State -cne 'device') { throw 'Selected device offline or unauthorized. Check USB authorization.' }
    return $rows[0].Id
}

function Invoke-FrontierDevice([string[]]$Command,[switch]$AllowMissingPid) {
    $lines=& $adb -s $device @Command
    if ($LASTEXITCODE -eq 1 -and $AllowMissingPid -and !$lines) { return '' }
    if ($LASTEXITCODE -ne 0) { throw "ADB $($Command[0]) failed (exit $LASTEXITCODE)." }
    return ($lines -join [Environment]::NewLine).Trim()
}

function Get-FrontierInstalledHash {
    $base=Invoke-FrontierDevice @('shell','pm','path','--user',$userId,$ExpectedPackage)
    if ($base -cnotmatch '\Apackage:(/[A-Za-z0-9._+/~=-]+/base\.apk)\z') {
        throw 'Cannot verify a single installed base.apk. No data will be removed.'
    }
    $checksum=Invoke-FrontierDevice @('shell','sha256sum',$Matches[1])
    return ($checksum -split '\s+')[0]
}

$listing=& $adb devices
if ($LASTEXITCODE -ne 0) { throw 'Could not enumerate Android devices.' }
$device=Select-FrontierDevice $listing $Serial
$abi=Invoke-FrontierDevice @('shell','getprop','ro.product.cpu.abilist64')
if (($abi -split ',') -cnotcontains 'arm64-v8a') { throw 'The target does not support arm64-v8a.' }
$userId=Invoke-FrontierDevice @('shell','am','get-current-user')
if ($userId -notmatch '^\d+$') { throw 'Could not identify the active Android user.' }
$Apk=(Get-Item -LiteralPath $Apk -ErrorAction Stop).FullName
# Keep the verified file read-only until ADB finishes installing it.
$lock=[IO.File]::OpenRead($Apk)
try {
    & "$PSScriptRoot\CheckAndroid.ps1" -Apk $Apk -Sdk $Sdk -ExpectedPackage $ExpectedPackage
    $expectedHash=(Get-FileHash -LiteralPath $Apk -Algorithm SHA256).Hash
    $packages=Invoke-FrontierDevice @('shell','pm','list','packages','-u','--user',$userId,$ExpectedPackage)
    if ($packages -and $packages -notmatch '^package:') { throw 'Could not determine installation state.' }
    $installed=($packages -split '\r?\n') -ccontains "package:$ExpectedPackage"
    if (!$installed) {
        if (!$PSCmdlet.ShouldProcess($device,"Install new $ExpectedPackage for Android user $userId")) { return }
        # -R also prevents replacing an app that appeared after the query.
        $result=Invoke-FrontierDevice @('install','-R','--user',$userId,$Apk)
        if ($result -notmatch '(?m)^Success\s*$') { throw 'Android did not confirm installation.' }
    }
    $installedHash=Get-FrontierInstalledHash
    if ($installedHash -ne $expectedHash) {
        if (!$installed -or !$UpdateFromSha256 -or $installedHash -ne $UpdateFromSha256) {
            throw 'Unexpected installed APK. Existing app left untouched.'
        }
        if (Invoke-FrontierDevice @('shell','pidof',$ExpectedPackage) -AllowMissingPid) {
            throw 'Close the running game before updating.'
        }
        if (!$PSCmdlet.ShouldProcess($device,"Update verified $ExpectedPackage while preserving its data")) { return }
        $result=Invoke-FrontierDevice @('install','-r','--user',$userId,$Apk)
        if ($result -notmatch '(?m)^Success\s*$' -or (Get-FrontierInstalledHash) -ne $expectedHash) {
            throw 'Android update or post-install APK verification failed.'
        }
    }
} finally { $lock.Dispose() }

$pidCommand=@('shell','pidof',$ExpectedPackage)
if (Invoke-FrontierDevice $pidCommand -AllowMissingPid) { throw 'Game already running. No forced restart.' }
if (!$PSCmdlet.ShouldProcess($device,"Launch and monitor $ExpectedPackage for $ObserveSeconds seconds")) { return }
$launch=Invoke-FrontierDevice @('shell','am','start','-W','--user',$userId,
    '-a','android.intent.action.MAIN','-c','android.intent.category.LAUNCHER','-p',$ExpectedPackage)
if ($launch -notmatch '(?m)^Status:\s*ok\s*$' -or $launch -match '(?m)^(Error|Warning):') {
    throw 'Android did not confirm a fresh launcher activity start.'
}
$gamePid=Invoke-FrontierDevice $pidCommand -AllowMissingPid
if ($gamePid -notmatch '^\d+$') { throw 'Game process not found after launcher start.' }
$watch=[Diagnostics.Stopwatch]::StartNew()
do {
    Start-Sleep -Seconds 1
    if ((Invoke-FrontierDevice $pidCommand -AllowMissingPid) -ne $gamePid) {
        throw "Game exited or restarted after $([int]$watch.Elapsed.TotalSeconds) s."
    }
} while ($watch.Elapsed.TotalSeconds -lt $ObserveSeconds)
Write-Output "PASS Android launch: $ExpectedPackage ARM64. Verified APK, stable process for $ObserveSeconds s. Gameplay not assessed."
