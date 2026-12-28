#Requires -Version 7.0
# Compare the same 18 equipped map/role pairs. Verification is read-only.
[CmdletBinding()]
param(
    [Parameter(Mandatory)][string]$InputPath,
    [Parameter(Mandatory)][string]$PressurePath,
    [Parameter(Mandatory)][string]$OutputFile,
    [string[]]$OverridePath=@(),
    [string[]]$PressureOverridePath=@()
)
$ErrorActionPreference='Stop'
Set-StrictMode -Version Latest
$target=$ExecutionContext.SessionState.Path.GetUnresolvedProviderPathFromPSPath($OutputFile)
if([IO.Path]::GetExtension($target) -ne '.md'){throw 'Wymagany plik docelowy .md'}
$validate=Join-Path $PSScriptRoot 'Report-B7Routes.ps1'
$campaign=Join-Path (Split-Path -Parent $PSScriptRoot) 'Content\FrontierData\Campaign.json'
$data=Get-Content -Raw -Encoding utf8 -LiteralPath $campaign|ConvertFrom-Json
$classes=($data.classes|Sort-Object id).namePL
$plain=@(& $validate -InputPath $InputPath -OverridePath $OverridePath -ValidateOnly -ValidationMaps 13,14,15)
$stress=@(& $validate -InputPath $PressurePath -OverridePath $PressureOverridePath -ValidateOnly -ValidationMaps 13,14,15)
if($plain.Count -ne 18 -or $stress.Count -ne 18){throw 'Potrzeba 18 kompletnych par prób'}
$pairs=for($i=0;$i -lt 18;$i++){
    $a=$plain[$i]
    $b=$stress[$i]
    $key="M$($a.map)-R$($a.role)"
    if($a.aimPauses -ne 0 -or $b.aimPauses -le 0){throw "Sprawdź kolejność wariantów w $key"}
    if($a.map -ne $b.map -or $a.role -ne $b.role -or $a.weapon -cne $b.weapon -or
       $a.level -ne $b.level -or $a.boss_damage -ne $b.boss_damage){throw "Niezgodna para $key"}
    [pscustomobject]@{
        map=$a.map
        role=$a.role
        label="$($a.map) • $($classes[$a.role])"
        normal=$a
        pressure=$b
        drift=($a.arenaFrame -ne $b.arenaFrame -or $a.preDeaths -ne $b.preDeaths -or
            ($a.kits-$a.boss_kits) -ne ($b.kits-$b.boss_kits))
        extraSeconds=$b.boss_s-$a.boss_s
        dpsChange=$b.boss_dps-$a.boss_dps
        newDeaths=$b.boss_deaths-$a.boss_deaths
    }
}
function Get-B7Total($items,[string]$field){
    ($items|Measure-Object -Property $field -Sum).Sum
}
function Format-B7PairValue([double]$value){
    $value.ToString('F1',[cultureinfo]'pl-PL')
}
function Get-B7PairLine($items,[string]$label){
    $count=$items.Count
    $cells=@(
        $label
        $count
        foreach($key in @('deaths','boss_deaths','boss_kits')){
            "$(Get-B7Total $items.normal $key) → $(Get-B7Total $items.pressure $key)"
        }
        foreach($key in @('kit_hp','boss_s','boss_dps')){
            $aMean=(Get-B7Total $items.normal $key)/$count
            $bMean=(Get-B7Total $items.pressure $key)/$count
            "$(Format-B7PairValue $aMean) → $(Format-B7PairValue $bMean)"
        }
        Get-B7Total $items.pressure 'aimPauses'
    )
    '| '+($cells -join ' | ')+' |'
}
function Get-B7PairTable([string]$title){
    "| $title | Pary | Zgony ogółem | Zgony u bossa | Apteczki u bossa | Leczenie HP | Boss s | DPS bossa | Przerwy |"
    '|---|---:|---:|---:|---:|---:|---:|---:|---:|'
}
$drift=@($pairs|Where-Object drift)
$longer=@($pairs|Where-Object extraSeconds -gt 0).Count
$more=@($pairs|Where-Object newDeaths -gt 0).Count
$fewer=@($pairs|Where-Object newDeaths -lt 0).Count
$before=Get-B7Total $plain 'boss_s'
$after=Get-B7Total $stress 'boss_s'
$limitBefore=@($plain|Where-Object deaths -ge 3).Count
$limitAfter=@($stress|Where-Object deaths -ge 3).Count
$summary=@(
    '# B7 • Celowanie pod presją na mapach 13–15'
    ''
    'Porównano 18 par pełnych przejść solo w UE na Windows z profilem mobilnym. W każdej parze klasa, mapa, poziom 15, broń, pancerz i początkowa pula bossa są takie same. Oba warianty mają cztery małe apteczki i jedną dużą.'
    ''
    'Strzałka prowadzi od wariantu podstawowego do wariantu z błędem celowania do 3,5° i przerwą w ostrzale na 0,6 s co 3 s w arenie. To celowe zakłócenie pracy bota. Test nie odtwarza zachowania użytkownika ani opóźnień telefonu.'
    ''
    "W $longer z 18 par walka z bossem trwała dłużej. Łączny czas ekspozycji na walkę z bossem zmienił się z $(Format-B7PairValue $before) s do $(Format-B7PairValue $after) s. Średnia różnica w parze wyniosła $(Format-B7PairValue (($after-$before)/18)) s i $(Format-B7PairValue ((Get-B7Total $pairs 'dpsChange')/18)) DPS."
    ''
    "Liczba zgonów w arenie wzrosła w $more parach, spadła w $fewer i pozostała bez zmian w $(18-$more-$fewer). Liczba misji z co najmniej trzema zgonami wyniosła $limitBefore → $limitAfter."
    ''
    '## Wyniki klas i map'
    ''
    'Zgony, apteczki i rozpoczęte przerwy to sumy. Leczenie to średnia liczba HP faktycznie odzyskanych z apteczek podczas całej misji. Czas ekspozycji jest mierzony od wejścia do areny do pokonania bossa. Uwzględnia ruch i przeładowania. DPS wyliczono z początkowej puli HP i pancerza bossa oraz czasu walki w każdej próbie. Tabele pokazują średnie czasów i DPS z prób.'
    ''
    Get-B7PairTable 'Klasa'
    foreach($r in 0..5){Get-B7PairLine @($pairs|Where-Object role -eq $r) $classes[$r]}
    Get-B7PairLine $pairs 'Razem'
    ''
    Get-B7PairTable 'Mapa'
    foreach($m in 13..15){
        $map=$data.maps|Where-Object id -eq $m
        Get-B7PairLine @($pairs|Where-Object map -eq $m) "$m. $($map.namePL) • $($map.bossPL)"
    }
    ''
    '## Kontrola porównywalności'
    ''
    "W $($pairs.Count-$drift.Count) z 18 par zgadzały się klatka wejścia na arenę, liczba wcześniejszych zgonów i liczba wcześniej zużytych apteczek."
    if($drift.Count){
        ''
        'Poniższe pary różniły się już przed starciem. Wynik może zależeć także od przebiegu trasy.'
        ''
        foreach($item in $drift){
            "- $($item.label) — klatka $($item.normal.arenaFrame) → $($item.pressure.arenaFrame), zgony $($item.normal.preDeaths) → $($item.pressure.preDeaths), apteczki $($item.normal.kits-$item.normal.boss_kits) → $($item.pressure.kits-$item.pressure.boss_kits)."
        }
    }
    ''
    'Każdą konfigurację sprawdzono raz w każdym wariancie. Wynik opisuje te sparowane próby. Do oceny rozrzutu potrzebne byłyby powtórzenia z różnymi przebiegami walki.'
    ''
    '## Wszystkie pary'
    ''
    Get-B7PairTable 'Mapa • klasa'
    foreach($item in $pairs){Get-B7PairLine @($item) $item.label}
)
[void][IO.Directory]::CreateDirectory((Split-Path -Parent $target))
$summary|Set-Content -LiteralPath $target -Encoding utf8
"Zweryfikowano 18 par. Raport zapisano w $target"
