#Requires -Version 7.0
# Validate CheckB7Routes output against the UE logs, then render the campaign report.
# Partial mode is for inspection during a running batch. It cannot certify coverage.
[CmdletBinding(DefaultParameterSetName='Report')]
param(
    [Parameter(Mandatory)][string]$InputPath,
    [Parameter(Mandatory,ParameterSetName='Report')][string]$OutputFile,
    [Parameter(Mandatory,ParameterSetName='Validation')][switch]$ValidateOnly,
    [Parameter(ParameterSetName='Validation')][ValidateRange(1,21)][ValidateScript({$_ -ne 16})][int[]]$ValidationMaps=(1..15)+(17..21),
    [string[]]$OverridePath=@(),
    [switch]$AllowPartial
)
$ErrorActionPreference='Stop'
Set-StrictMode -Version Latest
if(!$ValidateOnly){
    $target=$ExecutionContext.SessionState.Path.GetUnresolvedProviderPathFromPSPath($OutputFile)
    if([IO.Path]::GetExtension($target) -ne '.md'){throw 'Wymagany plik docelowy .md'}
}
$loadouts=Import-Csv -LiteralPath (Join-Path $PSScriptRoot 'B7Loadouts.csv')
$campaign=Join-Path (Split-Path -Parent $PSScriptRoot) 'Content\FrontierData\Campaign.json'
$data=Get-Content -Raw -Encoding utf8 -LiteralPath $campaign|ConvertFrom-Json
$maps=$data.maps
$playable=(1..15)+(17..21)
$classes=($data.classes|Sort-Object id).namePL

function Read-B7Number($value){
    $s=([string]$value).Replace(',','.')
    if($s -notmatch '^\d+(?:\.\d+)?$'){throw "Nieprawidłowa liczba $s"}
    $v=[double]::Parse($s,[cultureinfo]::InvariantCulture)
    if(![double]::IsFinite($v)){throw 'Wartość poza zakresem'}
    $v
}
function Get-B7Record($text,$pattern){
    $hits=[regex]::Matches($text,$pattern)
    if($hits.Count -ne 1){throw "Brak jednoznacznego wpisu $pattern"}
    $hits[0]
}
$intFields='map','role','level','deaths','boss_deaths','powers','boss_powers','rushes','boss_rushes','small','large','boss_kits','jobs'
$metrics=$intFields+@('kit_hp','damage','boss_damage','boss_s','boss_dps','active_s','total_s')
# A repeat supersedes the earlier attempt even if the latest run failed.
# Keep the originals in place and surface the failed or replaced trials.
$latest=@{}
$history=[Collections.Generic.List[string]]::new()
$sources=@{}
foreach($folder in (@($InputPath)+$OverridePath)){
    $root=(Resolve-Path -LiteralPath $folder).Path
    if($sources.ContainsKey($root)){throw "Powtórzony katalog $root"}
    $sources[$root]=$true
    $batch=$sources.Count
    $csv=Join-Path $root 'Routes.csv'
    $hasCsv=Test-Path -LiteralPath $csv
    $index=@{}
    if($hasCsv){
        foreach($entry in (Import-Csv -LiteralPath $csv)){
            $m=Read-B7Number $entry.map
            $r=Read-B7Number $entry.role
            if($m -notin $playable -or $r -notin 0..5){throw 'Id mapy lub klasy poza zakresem'}
            $key="M$m-R$r"
            if($index.ContainsKey($key)){throw "Powtórzona próba $key w serii $batch"}
            $index[$key]=$entry
        }
    }elseif(!$AllowPartial){throw "Brak Routes.csv w serii $batch"}
    $dirs=@(Get-ChildItem -LiteralPath $root -Directory -Filter 'M*-R*'|Sort-Object Name)
    if(!$dirs.Count){throw "Pusta seria $batch"}
    foreach($d in $dirs){
        $key=$d.Name
        if($key -cnotmatch '^M([1-9]|1[0-57-9]|2[01])-R([0-5])$'){throw "Nieznana próba $key"}
        $failed=Test-Path -LiteralPath (Join-Path $d.FullName 'failed.txt')
        $path=Join-Path $d.FullName 'pass.json'
        $passed=Test-Path -LiteralPath $path
        if($failed -and $passed){throw "Sprzeczne wyniki $key w serii $batch"}
        if($hasCsv -and $passed -ne $index.ContainsKey($key)){throw "Niespójny indeks $key w serii $batch"}
        if($latest.ContainsKey($key)){
            $old=$latest[$key]
            $history.Add("- $key — seria $($old.Batch), $($old.Status). Zastąpiono wynikiem z serii $batch.")
        }
        $status=if($failed){'test nieudany'}elseif(!$passed){'brak wyniku'}else{'ukończono'}
        $entry=if($hasCsv){$index[$key]}elseif($passed){Get-Content -Raw -LiteralPath $path|ConvertFrom-Json}
        $latest[$key]=[pscustomobject]@{Dir=$d.FullName;Entry=$entry;Batch=$batch;Status=$status}
        [void]$index.Remove($key)
    }
    if($index.Count){throw "Brak katalogów prób z serii $batch — $($index.Keys -join ', ')"}
}
$valid=foreach($key in $latest.Keys){
    if($ValidateOnly -and [int]($key.Split('-')[0].Substring(1)) -notin $ValidationMaps){continue}
    $entry=$latest[$key].Entry
    if(!$entry){
        if(!$AllowPartial){throw "$key — $($latest[$key].Status)"}
        continue
    }
    try{
        $m=Read-B7Number $entry.map
        $r=Read-B7Number $entry.role
        if($key -cne "M$m-R$r"){throw 'Niezgodny numer mapy lub klasy'}
        $dir=$latest[$key].Dir
        $row=Get-Content -Raw -LiteralPath (Join-Path $dir 'pass.json')|ConvertFrom-Json
        $log=Get-Content -Raw -Encoding utf8 -LiteralPath (Join-Path $dir "Route-$m.log")
        # A late PASS does not make an earlier rejected command valid.
        # Mirror the route error gate even when re-reading an archived ledger.
        if($log -match '(?m)^Log\w+: Error: |Fatal error:|Ensure condition failed|TravelFailure|FRONTIER_CREATURE missing|FRONTIER_TRAVERSE|FRONTIER_COMMAND FAIL'){
            throw 'Log UE zawiera błąd lub niedozwolony tryb przejścia'
        }
        $fields=@{}
        $line=Get-B7Record $log 'FRONTIER_B7_ROUTE ([^\r\n]+)'
        foreach($pair in $line.Groups[1].Value.Trim().Split(' ',[StringSplitOptions]::RemoveEmptyEntries)){
            $name,$v=$pair.Split('=')
            $fields.Add($name,(Read-B7Number $v))
        }
        $build=Get-B7Record $log "FRONTIER_TRIAL_BUILD map=$m role=$r level=(\d+) weapon=(\S+) hp=(\S+) armor=(\S+)"
        $ok=Get-B7Record $log "FRONTIER_ROUTE PASS map=$m role=$r frame=(\d+) deaths=(\d+) sectors=(\d+) jobs=(\d+)"
        $frames=[int]$ok.Groups[1].Value
        $fields.Add('total_s',[math]::Round($frames/30,2))
        $fields.Add('level',[int]$build.Groups[1].Value)
        $fields.Add('jobs',[int]$ok.Groups[4].Value)
        foreach($name in $metrics){
            $value=Read-B7Number $row.$name
            if(!$fields.ContainsKey($name) -or $value -ne $fields[$name] -or $value -ne (Read-B7Number $entry.$name) -or
                ($name -in $intFields -and $value -ne [math]::Floor($value))){throw "Niespójne pole $name"}
        }
        $tier=[int]($m -ge 8)
        $gear=@($loadouts|Where-Object {[int]$_.tier -eq $tier -and [int]$_.role -eq $r})
        if($gear.Count -ne 1 -or $row.level -ne [int]$gear[0].level -or $row.weapon -cne $entry.weapon -or
            $row.weapon -cne $build.Groups[2].Value -or $row.weapon -cne $gear[0].weapon -or
            [math]::Abs((Read-B7Number $build.Groups[3].Value)-[double]$gear[0].hp) -gt .001 -or
            [math]::Abs((Read-B7Number $build.Groups[4].Value)-[double]$gear[0].armor) -gt .001){
            throw 'Wyposażenie różni się od profilu kontrolnego'
        }
        $null=Get-B7Record $log "FRONTIER_KIT_TRIAL mode=1 role=$r deaths=$($row.deaths) small=$($row.small) large=$($row.large)\b"
        $null=Get-B7Record $log 'FRONTIER_PROFILE mobile=1\b'
        $null=Get-B7Record $log "FRONTIER_SHARED PASS map=$m pilots=1 worlds=1 landings=1 exits=1 mvp=1\b"
        $null=Get-B7Record $log "FRONTIER_FLIGHT END map=$m pickup=0 skipped=0\b"
        $null=Get-B7Record $log "FRONTIER_FLIGHT END map=$m pickup=1 skipped=0\b"
        $null=Get-B7Record $log "FRONTIER_MVP map=$m id=1 role=$r score=[0-9.]+ players=1 win=1\b"
        $starts=[regex]::Matches($log,'FRONTIER_PRESSURE pause frame=(\d+)')
        $pauses=$starts.Count
        # Older records predate the optional tracking-error fixture. Never
        # average clean-aim and pressure trials together, including reruns.
        foreach($source in @($row,$entry)){
            if($source.PSObject.Properties['pressure']){
                if([bool]::Parse([string]$source.pressure) -ne ($pauses -gt 0) -or
                    (Read-B7Number $source.pauses) -ne $pauses){throw 'Niespójna polityka celowania'}
            }elseif($pauses -gt 0){throw 'Brak oznaczenia próby z przerwami w celowaniu'}
        }
        $trace=Get-B7Record $log "FRONTIER_TRACE map=$m frames=$frames shots=(\d+) state=([a-fA-F0-9]{8})"
        $arena=Get-B7Record $log "FRONTIER_ROUTE arena map=$m frame=(\d+) "
        $first=[int]$arena.Groups[1].Value
        $last=$first-1
        foreach($pause in $starts){
            $at=[int]$pause.Groups[1].Value
            if($at -le $last -or $at -ge $frames -or ($at%90) -ne 0){throw 'Błędna klatka przerwy w celowaniu'}
            $last=$at
        }
        $map=$maps|Where-Object id -eq $m
        # The ship couples its main terminal with a second required side panel.
        $expectedJobs=if($m -eq 1){2}else{$map.objectives.Count}
        if($row.jobs -ne $expectedJobs -or [int]$ok.Groups[3].Value -ne $map.sectors -or [int]$trace.Groups[1].Value -le 0 -or
            $row.deaths -ne [int]$ok.Groups[2].Value -or $row.boss_deaths -gt $row.deaths -or
            $row.deaths -ne [regex]::Matches($log,"FRONTIER_ROUTE respawn map=$m ").Count -or
            $row.boss_deaths -ne [regex]::Matches($log,"FRONTIER_ROUTE respawn map=$m count=\d+ arena=1 ").Count){
            throw 'Błędne liczniki ukończenia misji lub odrodzeń'
        }
        if($row.powers -ne [regex]::Matches($log,"FRONTIER_POWER class=$r ").Count -or
            $row.boss_powers -gt $row.powers -or $row.boss_rushes -gt $row.rushes -or
            $row.boss_rushes -gt $row.boss_powers -or $row.rushes -gt $row.powers -or
            ($r -ne 4 -and $row.rushes -gt 0)){throw 'Błędne liczniki umiejętności'}
        $kits=$row.small+$row.large
        if($row.small -gt 4 -or $row.large -gt 1 -or $row.boss_kits -gt $kits -or
            ($kits -gt 0) -ne ($row.kit_hp -gt 0) -or
            $row.kit_hp -gt [double]$gear[0].hp*(.5*$row.small+.8*$row.large)+.02){
            throw 'Niewiarygodne zużycie apteczek lub uzyskane leczenie'
        }
        # The log rounds HP and DPS to 0.01 and elapsed seconds to 0.001.
        $tolerance=.006+.005*$row.boss_s+.0005*$row.boss_dps
        if($row.boss_s -le 0 -or $row.boss_damage -le 0 -or $row.boss_dps -le 0 -or $row.damage -le 0 -or
            $row.boss_s -gt $row.active_s -or $row.boss_s -gt ($frames-[int]$arena.Groups[1].Value)/30+.1 -or
            [math]::Abs($row.boss_damage-$row.boss_s*$row.boss_dps) -gt $tolerance){
            throw 'Niespójny czas walki lub obrażenia na sekundę'
        }
        $row|Add-Member -NotePropertyMembers @{
            batch=$latest[$key].Batch
            aimPauses=$pauses
            arenaFrame=$first
            sectors=$map.sectors
            reacquired=[regex]::Matches($log,'FRONTIER_ROUTE reacquire ').Count
            shots=[int]$trace.Groups[1].Value
            state=$trace.Groups[2].Value
            preDeaths=$row.deaths-$row.boss_deaths
            kits=$kits
        }
        $row
    }catch{throw "$key — $($_.Exception.Message)"}
}
$rows=@($valid|Sort-Object map,role)
$expected=if($ValidateOnly){6*@($ValidationMaps|Sort-Object -Unique).Count}else{6*$playable.Count}
if(!$rows.Count -or (!$AllowPartial -and $rows.Count -ne $expected)){
    throw "Niepełny zestaw, odczytano $($rows.Count) z $expected prób."
}
if(!$AllowPartial -and !($rows|Where-Object boss_rushes -gt 0)){throw 'Nie zarejestrowano szarży Tytana'}
$pressured=@($rows|Where-Object aimPauses -gt 0).Count
if($pressured -and $pressured -ne $rows.Count){throw 'Nie łącz różnych wariantów celowania w jednym raporcie'}
if($ValidateOnly){return $rows}

function Get-B7Sum($items,[string]$field){
    ($items|Measure-Object -Property $field -Sum).Sum
}
function Format-B7Number([double]$value,[int]$places=1){
    $value.ToString("F$places",[cultureinfo]'pl-PL')
}
function Get-B7Median($items,[string]$field){
    $values=@($items.$field|Sort-Object)
    $middle=[int][math]::Floor($values.Count/2)
    if($values.Count % 2){return $values[$middle]}
    ($values[$middle-1]+$values[$middle])/2
}
function Get-B7Summary($items,[string]$label){
    $n=$items.Count
    $clean=@($items|Where-Object deaths -eq 0).Count
    $limit=@($items|Where-Object deaths -ge 3).Count
    $cells=@(
        $label
        $n
        $clean
        $limit
        "$(Get-B7Sum $items 'preDeaths') / $(Get-B7Sum $items 'boss_deaths')"
        "$(Get-B7Sum $items 'small') / $(Get-B7Sum $items 'large')"
        Get-B7Sum $items 'boss_kits'
        Format-B7Number ((Get-B7Sum $items 'kit_hp')/$n)
        "$(Get-B7Sum $items 'powers') / $(Get-B7Sum $items 'boss_powers')"
        Format-B7Number (Get-B7Median $items 'active_s')
        Format-B7Number (Get-B7Median $items 'boss_s')
        Format-B7Number (Get-B7Median $items 'boss_dps')
    )
    '| '+($cells -join ' | ')+' |'
}
function Get-B7Heading([string]$label){
    "| $label | Próby | Bez zgonów | ≥3 zgony | Zgony trasa / boss | Apteczki M / D | U bossa | HP na próbę | Moce ogółem / boss | Misja s | Boss s | DPS bossa |"
    '|---|---:|---:|---:|---:|---:|---:|---:|---:|---:|---:|---:|'
}
function Get-B7Classes($items){
    Get-B7Heading 'Klasa'
    foreach($role in 0..5){
        $group=@($items|Where-Object role -eq $role)
        if($group.Count){Get-B7Summary $group $classes[$role]}
    }
}
$times=@($rows|Where-Object deaths -ge 3)
$summary=@(
    '# B7 • Wyniki pełnych misji solo'
    ''
    if($AllowPartial){'**Raport roboczy. Obejmuje tylko ukończone próby z dostępnymi pomiarami.**'}
    else{'**Komplet 120 przejść. W każdej z 20 misji sprawdzono 6 klas od startu do ewakuacji.**'}
    ''
    if($pressured){
        "Wariant z błędem celowania do 3,5° i przerwą w ostrzale na 0,6 s co 3 s podczas walki z bossem. Zarejestrowano $(Get-B7Sum $rows 'aimPauses') rozpoczętych przerw."
    }else{
        'Wariant bez dodatkowych przerw w ostrzale i bez symulowanego błędu celowania.'
    }
    ''
    "Zweryfikowano $($rows.Count)/$expected przejść. Łączna liczba zgonów wyniosła $(Get-B7Sum $rows 'deaths'), w tym $(Get-B7Sum $rows 'boss_deaths') podczas walki z bossem. Liczba szarż Tytana na arenach wyniosła $(Get-B7Sum $rows 'boss_rushes')."
    ''
    "Suma sektorów sprawdzonych w tych przejściach wyniosła $(Get-B7Sum $rows 'sectors'). Liczba wykonanych zadań wyniosła $(Get-B7Sum $rows 'jobs'). Logi każdej próby potwierdzają jedno lądowanie, jedną ewakuację i wybór MVP."
    ''
    "Na każde podejście przypadały cztery małe apteczki i jedna duża. Zużycie małych apteczek wyniosło $(Get-B7Sum $rows 'small'), a dużych $(Get-B7Sum $rows 'large'). Przywróciły $(Format-B7Number (Get-B7Sum $rows 'kit_hp')) HP."
    ''
    if($sources.Count -gt 1){
        '## Ponowne próby'
        ''
        'Zestawienie obejmuje ostatni wynik każdej pary mapy i klasy. Kolejność serii odpowiada kolejności katalogów przekazanych do raportu. M oznacza numer mapy, a R numer klasy od 0 do 5 w kolejności tabeli klas.'
        ''
        $history
        ''
    }
    '## Wyniki klas'
    ''
    'Czasy i DPS w podsumowaniach są medianami. HP na próbę to średnie faktyczne leczenie z apteczek. Zgony, apteczki i aktywacje mocy są sumami. Kolumna „U bossa” obejmuje małe i duże apteczki zużyte w arenie.'
    ''
    Get-B7Classes $rows
    Get-B7Summary $rows 'Razem'
    ''
    '## Mapa i przeciwnik końcowy'
    ''
    Get-B7Heading 'Mapa • boss'
    foreach($id in $playable){
        $group=@($rows|Where-Object map -eq $id)
        if(!$group.Count){continue}
        $map=$maps|Where-Object id -eq $id
        Get-B7Summary $group "$id. $($map.namePL) • $($map.bossPL)"
    }
    ''
    '## Wyposażenie i poziom'
    ''
    'Profile zaczynają z pełnym zapasem apteczek. Każda próba ma własny zapis testowy. Przejście na wyższy poziom ekwipunku od mapy 8 wpływa na porównanie trudności obu części kampanii.'
    ''
    foreach($tier in 0..1){
        $level=if($tier){15}else{1}
        $tierRows=@($rows|Where-Object level -eq $level)
        if(!$tierRows.Count){continue}
        if($tier){'### Mapy 8–15 i 17–21 • poziom 15, sześć części pancerza, dwa moduły i talenty'}
        else{'### Mapy 1–7 • poziom 1, dwie części pancerza'}
        ''
        Get-B7Heading 'Klasa • broń'
        foreach($role in 0..5){
            $group=@($tierRows|Where-Object role -eq $role)
            if($group.Count){Get-B7Summary $group "$($classes[$role]) • $($group[0].weapon)"}
        }
        ''
    }
    '## Interpretacja'
    ''
    '- Test w wersji Windows z profilem mobilnym UE. Bot używa bezpośrednich komend ruchu i celowania z symulacją 30 kroków na sekundę. Wynik nie mierzy jakości dotyku, wydajności Androida ani skuteczności graczy.'
    '- DPS to suma HP i pancerza pozostałych przy wejściu na arenę podzielona przez aktywny czas do śmierci bossa. Wlicza ruch, przeładowanie i powrót do walki po zgonie. Pomija ewakuację. Czas misji obejmuje aktywną symulację.'
    '- Bot aktywuje moc Tytana tylko na zamkniętej arenie, po sprawdzeniu podłoża i przeszkód. Pozostałe klasy korzystają z własnych umiejętności także po drodze. Wyższy DPS klasy ofensywnej jest zamierzony. Test solo nie mierzy wsparcia drużyny.'
    if((Get-B7Sum $rows 'reacquired') -gt 0){
        '- Po sześciu sekundach bez trafienia bot może zmienić pozycję, aby odzyskać linię strzału. Zarejestrowano takie manewry w następujących próbach — '+
            (($rows|Where-Object reacquired -gt 0|ForEach-Object {"M$($_.map)-R$($_.role) ×$($_.reacquired)"}) -join ', ')+'.'
    }
    "- Tryb solo pozwala ponawiać walkę od punktu kontrolnego. Co najmniej trzy zgony odnotowano w $($times.Count) z $($rows.Count) prób. To kryterium ułatwia wskazanie trudnych walk przed testami kooperacji."
    ''
    if($times.Count){
        '### Próby z co najmniej trzema zgonami'
        ''
        foreach($case in $times){
            "- Mapa $($case.map), $($classes[$case.role]) — $($case.preDeaths) po drodze, $($case.boss_deaths) w arenie."
        }
        ''
    }
    '## Rejestr pomiarów'
    ''
    'M / D oznacza małe i duże apteczki. Ślad odpowiada wpisowi FRONTIER_TRACE w logu danej próby. Obrażenia misji pochodzą z licznika udziału gracza. Pula bossa oznacza HP z pancerzem na początku pomiaru.'
    ''
    '| Seria | Mapa | Klasa | Broń | Zgony trasa / boss | M / D | Leczenie HP | Moce | Szarże | Strzały | Obrażenia | Pula bossa | Boss s | DPS | Misja s | Ślad |'
    '|---:|---:|---|---|---:|---:|---:|---:|---:|---:|---:|---:|---:|---:|---:|---|'
    foreach($row in $rows){
        $cells=@(
            $row.batch
            $row.map
            $classes[$row.role]
            $row.weapon
            "$($row.preDeaths) / $($row.boss_deaths)"
            "$($row.small) / $($row.large)"
            Format-B7Number $row.kit_hp 2
            $row.powers
            $row.rushes
            $row.shots
            Format-B7Number $row.damage 2
            Format-B7Number $row.boss_damage 2
            Format-B7Number $row.boss_s 3
            Format-B7Number $row.boss_dps 2
            Format-B7Number $row.active_s 3
            $row.state
        )
        '| '+($cells -join ' | ')+' |'
    }
)
[void][IO.Directory]::CreateDirectory((Split-Path -Parent $target))
$summary|Set-Content -LiteralPath $target -Encoding utf8
"Zweryfikowano $($rows.Count)/$expected przejść. Raport zapisano w $target"
