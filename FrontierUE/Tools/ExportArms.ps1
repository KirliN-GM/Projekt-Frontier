# Rebuild the local, self-contained gallery and binary glTFs from the actual game builder.
# Run from any directory. No editor, install, server, asset download or external npm module.
[CmdletBinding()]
param([switch]$AllGrades)
$ErrorActionPreference = 'Stop'
$root = Split-Path -Parent $PSScriptRoot
$save = Join-Path $root 'Saved\Armory'
[void][System.IO.Directory]::CreateDirectory($save)
$oldInclude = $env:INCLUDE
$oldLib = $env:LIB
Push-Location -LiteralPath $save
try {
    $source = Join-Path $PSScriptRoot 'ExportArms.cpp'
    $programFiles = [Environment]::GetFolderPath('ProgramFilesX86')
    $vswhere = "$programFiles\Microsoft Visual Studio\Installer\vswhere.exe"
    $vs = & $vswhere -latest -products '*' -requires Microsoft.VisualStudio.Component.VC.Tools.x86.x64 -property installationPath
    if (!$vs) { throw 'MSVC not found' }
    $vc = (Get-ChildItem "$vs\VC\Tools\MSVC" -Directory | Sort-Object { [version]$_.Name } -Descending | Select-Object -First 1).FullName
    $kit = "$programFiles\Windows Kits\10"
    $sdk = (Get-ChildItem "$kit\Include" -Directory | Where-Object { Test-Path "$kit\Lib\$($_.Name)\um\x64\kernel32.lib" } | Sort-Object { [version]$_.Name } -Descending | Select-Object -First 1).Name
    if (!$sdk) { throw 'Windows SDK not found' }
    $env:INCLUDE = "$vc\include;$kit\Include\$sdk\ucrt;$kit\Include\$sdk\um;$kit\Include\$sdk\shared"
    $env:LIB = "$vc\lib\x64;$kit\Lib\$sdk\ucrt\x64;$kit\Lib\$sdk\um\x64"
    & "$vc\bin\Hostx64\x64\cl.exe" /nologo /std:c++17 /EHsc /utf-8 /O2 /W4 /permissive- $source '/Fe:ExportArms.exe'
    if ($LASTEXITCODE) { throw 'Could not compile ExportArms' }
    & "$vc\bin\Hostx64\x64\cl.exe" /nologo /std:c++17 /EHsc /utf-8 /O2 /W4 /WX /permissive- (Join-Path $PSScriptRoot 'ArmsConnectivity.test.cpp') '/Fe:ArmsConnectivity.exe'
    if ($LASTEXITCODE) { throw 'Could not compile mesh connectivity check' }
    & '.\ArmsConnectivity.exe'
    if ($LASTEXITCODE) { throw 'Loose fittings detected' }
    if ($AllGrades) { & '.\ExportArms.exe' --all-grades } else { & '.\ExportArms.exe' }
    if ($LASTEXITCODE) { throw 'Armory geometry check failed' }
    & node "$PSScriptRoot\ArmsGallery.cjs"
    if ($LASTEXITCODE) { throw 'Gallery check failed' }
    Write-Output (Join-Path $save 'Frontier.html')
} finally {
    $env:INCLUDE = $oldInclude
    $env:LIB = $oldLib
    Pop-Location
}
