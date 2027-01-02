# Windows PowerShell 5.1 or PowerShell 7. Produce a single ARM64 development APK.
[CmdletBinding()]
param(
    [string]$UnrealRoot="$env:USERPROFILE\Epic Games\UE_5.9",
    [string]$Sdk,
    [string]$Java,
    [switch]$CheckOnly,
    [switch]$CompileOnly,
    [switch]$CookOnly,
    [switch]$ReuseCook,
    [switch]$SkipEditor
)
$ErrorActionPreference='Stop'
$root=Split-Path -Parent $PSScriptRoot
$project="$root\Frontier.uproject"
$release=& "$PSScriptRoot\AndroidRelease.ps1" -Root $root
$logs="$root\Saved\AndroidQA"
$engine="$UnrealRoot\Engine"
# Optional machine-local paths live under Saved, never in the project configuration.
if (Test-Path -LiteralPath "$logs\Toolchain.json" -PathType Leaf) {
    $paths=Get-Content -LiteralPath "$logs\Toolchain.json" -Raw | ConvertFrom-Json
    if (!$Sdk) { $Sdk=$paths.Sdk }
    if (!$Java) { $Java=$paths.Java }
    if (!$env:GRADLE_USER_HOME -and $paths.Gradle) { $env:GRADLE_USER_HOME=$paths.Gradle }
}
if (!$Sdk) {
    $Sdk=@("$logs\Sdk",$env:ANDROID_HOME,$env:ANDROID_SDK_ROOT,"$env:LOCALAPPDATA\Android\Sdk") |
        Where-Object { $_ -and (Test-Path -LiteralPath "$_\ndk\27.2.12479018\source.properties") } |
        Select-Object -First 1
}
if (!$Sdk) { throw 'Set -Sdk to an Android SDK containing Android 36 and NDK 27.2.12479018.' }
if (!$Java) { $Java=$env:JAVA_HOME }
if (!$Java) { $Java="$env:ProgramFiles\Android\Android Studio\jbr" }
$ndk="$Sdk\ndk\27.2.12479018"
$dotnet="$engine\Binaries\ThirdParty\DotNet\10.0\win-x64\dotnet.exe"
$ubt="$engine\Binaries\DotNET\UnrealBuildTool\UnrealBuildTool.dll"
$uat="$engine\Binaries\DotNET\AutomationTool\AutomationTool.dll"
if (($CookOnly -and ($ReuseCook -or $CompileOnly)) -or ($CompileOnly -and $ReuseCook)) { throw 'Select only one build stage.' }
foreach ($file in $project,$dotnet,$ubt,$uat,"$engine\Binaries\Android\UnrealGame.target",
    "$ndk\source.properties","$Sdk\platforms\android-36\android.jar","$Sdk\build-tools\36.0.0\aapt.exe","$Java\bin\java.exe") {
    if (!(Test-Path -LiteralPath $file -PathType Leaf)) { throw "Required engine or toolchain file missing: $file" }
}
if (!$CookOnly -and !$CompileOnly -and !(Test-Path -LiteralPath "$Sdk\licenses\android-sdk-license" -PathType Leaf)) {
    throw 'Android SDK licence is missing. Review and accept it with the Android SDK Manager before packaging.'
}
$env:ANDROID_HOME=$Sdk
$env:ANDROID_SDK_ROOT=$Sdk
$env:JAVA_HOME=$Java
$env:NDK_ROOT=$env:NDKROOT=$env:ANDROID_NDK_ROOT=$env:ANDROID_NDK_HOME=$ndk
$env:Path="$Java\bin;$Sdk\platform-tools;$Sdk\cmake\3.22.1\bin;$env:Path"
$env:DOTNET_CLI_TELEMETRY_OPTOUT='1'
$env:uebp_EngineSavedFolder="$logs\UAT"
$env:uebp_LogFolder=$env:uebp_FinalLogFolder="$logs\Logs"
if (!$env:GRADLE_USER_HOME) { $env:GRADLE_USER_HOME="$logs\Gradle" }
# Reuse the project's development certificate, if present, for in-place upgrades.
# The desktop shortcut can point at a separate local AndroidQA cache under Saved.
# Never copy the keystore to the project, the staged APK data or version control.
if (!$env:ANDROID_USER_HOME) {
    $cache=Split-Path -Parent $env:GRADLE_USER_HOME
    foreach ($homeDir in "$logs\User","$cache\User") {
        if ((Split-Path -Leaf (Split-Path -Parent $homeDir)) -eq 'AndroidQA' -and
            (Test-Path -LiteralPath "$homeDir\debug.keystore" -PathType Leaf)) {
            $env:ANDROID_USER_HOME=$homeDir
            break
        }
    }
}
foreach ($d in $logs,$env:uebp_EngineSavedFolder,$env:uebp_LogFolder,$env:GRADLE_USER_HOME) {
    [void][IO.Directory]::CreateDirectory($d)
}
& $dotnet $ubt -Mode=ValidatePlatforms -Session=FrontierAndroidSDK -OutputSDKs -Platforms=Android "-project=$project" "-log=$logs\AndroidSDK-$PID.log"
if ($LASTEXITCODE -ne 0 -or !(Select-String -Quiet -LiteralPath "$logs\AndroidSDK-$PID.log" -Pattern '##PlatformValidate: Android VALID ')) {
    throw "Android SDK validation failed. See $logs\AndroidSDK-$PID.log"
}
if ($CheckOnly) { Write-Output 'Android toolchain OK. No APK built.'; return }
function Test-FrontierAndroidSurfaces {
    $assets=& "$PSScriptRoot\BuildRelief.ps1" -ListPackages
    foreach ($asset in $assets) {
        $relative="Content\Frontier\Surfaces\Relief\$asset"
        $built="$root\Saved\Cooked\Android_ETC2\Frontier\$relative"
        if (!(Test-Path -LiteralPath $built -PathType Leaf) -or (Get-Item -LiteralPath $built).Length -lt 128) {
            throw "Missing or incomplete Android material package $asset. Run a full cook."
        }
        if ($ReuseCook -and (Test-Path -LiteralPath "$root\$relative" -PathType Leaf) -and
            (Get-Item -LiteralPath "$root\$relative").LastWriteTimeUtc -gt (Get-Item -LiteralPath $built).LastWriteTimeUtc) {
            throw "The editor package $asset is newer than its cooked copy. Run a full cook."
        }
    }
    foreach ($asset in 'Maps\MapOne.umap','Maps\RedArsenal.umap') {
        if (!(Test-Path -LiteralPath "$root\Saved\Cooked\Android_ETC2\Frontier\Content\$asset" -PathType Leaf)) {
            throw "Missing cooked package $asset. Run a full build first."
        }
    }
}
if ($ReuseCook) { Test-FrontierAndroidSurfaces }
if (!$CookOnly) {
    & $dotnet $ubt Frontier Android Development "-Project=$project" "-Log=$logs\AndroidUBT-$PID.log" -NoHotReloadFromIDE -MaxParallelActions=4 -NoUBA "-UBARootDir=$logs\UBA" -SkipDeploy
    if ($LASTEXITCODE -ne 0) { throw "ARM64 compilation failed. See $logs\AndroidUBT-$PID.log" }
    if ($CompileOnly) { return }
}
if (!$SkipEditor -and !$ReuseCook) { & "$PSScriptRoot\Build.ps1" -UnrealRoot $UnrealRoot }
# Only a new cook needs editor packages. CompileOnly and CheckOnly exit above.
if (!$ReuseCook) { & "$PSScriptRoot\BuildRelief.ps1" -UnrealRoot $UnrealRoot }
$cookFlags='-SkipZenStore -Multiprocess -NoAssetRegistryCache -NoP4 -NoSound -NoLiveCoding -NoTurnkey -NoAnalytics -NoSendAnalytics -NoSourceControl -NoEpicPortal -NoOnlineSubsystem -NoNetwork -NoEOS -NoCrashReportClient -NoZenAutoLaunch -NoZen -NoZenService -NoSharedDDC -DDC=(EnginePak=InstalledEnginePak,Local) -NoEditorDomain -NoXGE -NoUBA -corelimit=6 -ini:Engine:[HTTP]:bEnableHttp=False,[HTTP]:bUseNullHttp=True'
# A local file cook needs neither the Zen oplog nor connected editor services.
$cookFlags+=' -ini:Editor:[EditorDomain]:CookAttachmentsEnabled=False -NoCrashReports -NoCrashDialog -NoEditorDomainRead -NoEditorDomainWrite'
$cookFlags+=' -DisablePlugins=Bridge,Fab,EOSShared,EOSOverlayInputProvider,OnlineServicesEOS,OnlineServicesEOSGS,OnlineServicesEpicCommon,OnlineSubsystemEOS,SocketSubsystemEOS,EOSVoiceChat,EditorTelemetry,RuntimeTelemetry,StudioTelemetry,HttpInsights,AIAssistant,LauncherChunkInstaller,ModelContextProtocol'
$arguments=@("-ScriptsForProject=$project",'BuildCookRun','-nop4','-utf8output','-nocompileeditor','-skipbuildeditor',
    "-project=$project",'-target=Frontier',"-unrealexe=$engine\Binaries\Win64\UnrealEditor-Cmd.exe",
    '-platform=Android','-cookflavor=ETC2','-installed','-nozenstore','-skipbuild',
    '-clientconfig=Development','-nocompile','-nocompileuat',"-AdditionalCookerOptions=$cookFlags")
if ($ReuseCook) { $arguments+='-skipcook' } else { $arguments+='-cook' }
if (!$CookOnly) { $arguments+=@('-stage','-package','-pak','-iostore','-compressed') }
# Keep Android validation separate from the multiprocess cook.
$previousSetup=$env:UE_SKIP_UBT_SDK_SETUP
try {
    $env:UE_SKIP_UBT_SDK_SETUP='1'
    & $dotnet $uat @arguments | Tee-Object -FilePath "$logs\AndroidPackage.log"
} finally {
    $env:UE_SKIP_UBT_SDK_SETUP=$previousSetup
}
if ($LASTEXITCODE -ne 0) { throw "AutomationTool failed. See $logs\AndroidPackage.log" }
if (!$ReuseCook) {
    # A fallback shader can still leave a correctly named file in the cook.
    $failure='Failed to compile Material.*M_PF_|Failed to (load|find object).*(M_PF_|T_PF_)|Missing shader map for material .*M_PF_|M_PF_.*Default Material will be used'
    if (Select-String -Quiet -LiteralPath "$logs\AndroidPackage.log" -Pattern $failure) {
        throw "Android surface load or shader compilation failed. See $logs\AndroidPackage.log"
    }
    Test-FrontierAndroidSurfaces
}
if ($CookOnly) { return }
$outputs=@(Get-ChildItem -LiteralPath "$root\Binaries\Android" -File -Filter 'Frontier*arm64*.apk' |
    Where-Object { $_.Name -match '^Frontier(?:-Android-Development)?-arm64(?:-es3[12])?\.apk$' })
if ($outputs.Count -ne 1) { throw "Expected one ARM64 development APK. Found $($outputs.Count)." }
& "$PSScriptRoot\CheckAndroid.ps1" -Apk $outputs[0].FullName -Sdk $Sdk -UnrealRoot $UnrealRoot -ExpectedVersionCode $release.Code -ExpectedVersionName $release.Version -RequireRelief
$destination=$release.Path
[void][IO.Directory]::CreateDirectory((Split-Path -Parent $destination))
Copy-Item -LiteralPath $outputs[0].FullName -Destination $destination -Force
if ((Get-FileHash -LiteralPath $destination).Hash -ne (Get-FileHash -LiteralPath $outputs[0].FullName).Hash) {
    throw 'APK checksum mismatch after copy.'
}
Write-Output "Verified APK: $destination"
