[CmdletBinding()]
param([string]$Root=(Split-Path -Parent $PSScriptRoot))
$ErrorActionPreference='Stop'
$config=Get-Content -LiteralPath (Join-Path $Root 'Config\Android\AndroidEngine.ini')
$names=@($config -cmatch '^VersionDisplayName=')
$codes=@($config -cmatch '^StoreVersion=')
if ($names.Count -ne 1 -or $codes.Count -ne 1 -or
    $names[0] -cnotmatch '^VersionDisplayName=[0-9]+(?:\.[0-9]+){1,3}(?:-[a-zA-Z0-9.-]+)?$' -or
    $codes[0] -cnotmatch '^StoreVersion=[1-9][0-9]*$') { throw 'Invalid or ambiguous Android version.' }
$version=$names[0].Split('=')[1]
[pscustomobject]@{
    Version=$version
    Code=[int]$codes[0].Split('=')[1]
    Path=Join-Path $Root "Builds\Android\ProjectFrontier-$version.apk"
}
