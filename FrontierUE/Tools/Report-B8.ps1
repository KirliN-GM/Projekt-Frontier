#Requires -Version 7.0
# Aggregate matched runs from Stats.csv. All calculations use the raw numbers.
[CmdletBinding(DefaultParameterSetName='Report')]
param(
    [Parameter(Mandatory,ParameterSetName='Report')][string]$InputPath,
    [Parameter(Mandatory,ParameterSetName='Report')][string]$OutputFile,
    [Parameter(Mandatory,ParameterSetName='Test')][switch]$SelfTest
)
$ErrorActionPreference='Stop'
Set-StrictMode -Version Latest
$scenes=[ordered]@{
    Landing='Lądowanie'
    Crowd='Tłum'
    Impact='Trafienia'
    Fall='Upadki'
    Boss='Boss'
}
$fields=@('Frames','PeakMiB','FrameMedian','FrameP95','FrameP99','FrameMax',
    'GameP95','RenderP95','GPUP95','VRAMP95','DrawsP95','SkinMean','SkinP95',
    'SkinP99','UploadMean','SkinnedMean','DetailPeak','DeathFrames','Hits',
    'Kits','SaveMax','DecodeMax')

function Read-B8Number($value,[string]$field){
    $s=([string]$value).Trim().Replace(',','.')
    if(!$s -and $field -in 'GPUP95','VRAMP95'){return $null}
    if($s -notmatch '^\d+(?:\.\d+)?(?:[eE][+-]?\d+)?$'){throw "Błędna wartość $field w Stats.csv"}
    $n=[double]::Parse($s,[cultureinfo]::InvariantCulture)
    if(![double]::IsFinite($n)){throw "Poza zakresem w kolumnie $field"}
    if($field -in 'Hz','Map','Pass','Frames' -and [math]::Floor($n) -ne $n){throw "Wymagana liczba całkowita w $field"}
    $n
}
function Get-B8Median($numbers){
    $sorted=@($numbers|Sort-Object)
    $middle=[int][math]::Floor($sorted.Count/2)
    if($sorted.Count%2){return $sorted[$middle]}
    ($sorted[$middle-1]+$sorted[$middle])/2
}
function Format-B8($number,[int]$places=2){
    if($null -eq $number){return '—'}
    ([double]$number).ToString("F$places",[cultureinfo]'pl-PL')
}
function Format-B8Change($before,$after){
    if($null -eq $before -or $null -eq $after -or $before -eq 0){return '—'}
    $pct=100*($after-$before)/$before
    if($pct -eq 0){return '0,0%'}
    $sign=if($pct -gt 0){'+'}else{'−'}
    if([math]::Abs($pct) -lt .05){return "$sign<0,1%"}
    "$sign$(Format-B8 ([math]::Abs($pct)) 1)%"
}
function Format-B8Pair($group,[string]$key,[int]$places=2){
    $before=$group.Base[$key]
    $after=$group.B8[$key]
    if($null -eq $before -and $null -eq $after){return '—'}
    "$(Format-B8 $before $places) → $(Format-B8 $after $places)"
}
function Get-B8Groups([object[]]$records){
    if(!$records.Count){throw 'Brak wyników w Stats.csv'}
    $measures=$fields+@('RigPeakMiB','TrianglesMax'|Where-Object {$records[0].PSObject.Properties[$_]})
    $pairs=@{}
    $runs=@{}
    foreach($row in $records){
        $hz=Read-B8Number $row.Hz 'Hz'
        $map=Read-B8Number $row.Map 'Map'
        $pass=Read-B8Number $row.Pass 'Pass'
        $scene=$row.Scene
        $policy=$row.Policy
        if($hz -notin 30,60 -or $map -lt 1 -or $scene -cnotin $scenes.Keys -or $policy -cnotin 'Base','B8'){
            throw "Nieznany wariant $hz Hz / M$map / $scene / $policy"
        }
        $run="$hz-M$map-P$pass"
        $id="$run-$scene"
        if(!$pairs.ContainsKey($id)){
            $pairs[$id]=@{Hz=$hz;Map=$map;Pass=$pass;Scene=$scene}
            $runs[$run]=1+[int]$runs[$run]
        }
        if($pairs[$id].ContainsKey($policy)){throw "Duplikat $id $policy"}
        $values=@{}
        foreach($key in $measures){$values[$key]=Read-B8Number $row.$key $key}
        if($values.Frames -le 0 -or $values.FrameMedian -le 0 -or $values.FrameMedian -gt $values.FrameP95 -or
           $values.FrameP95 -gt $values.FrameP99 -or $values.FrameP99 -gt $values.FrameMax -or
           $values.SkinP95 -gt $values.SkinP99){throw "Niespójne klatki lub percentyle $id $policy"}
        $pairs[$id][$policy]=$values
    }
    foreach($key in $runs.Keys){
        if($runs[$key] -ne $scenes.Count){throw "Brak sceny w $key"}
    }
    $groups=@{}
    foreach($pair in $pairs.Values){
        if(!$pair.ContainsKey('Base') -or !$pair.ContainsKey('B8')){
            throw "Niepełna para $($pair.Hz) Hz / M$($pair.Map) / $($pair.Scene) / próba $($pair.Pass)"
        }
        $id="$($pair.Hz)-$($pair.Map)-$($pair.Scene)"
        if(!$groups.ContainsKey($id)){$groups[$id]=[Collections.Generic.List[object]]::new()}
        $groups[$id].Add($pair)
    }
    foreach($items in $groups.Values){
        $first=$items[0]
        $out=[ordered]@{
            Hz=$first.Hz
            Map=$first.Map
            Scene=$first.Scene
            Order=[array]::IndexOf(@($scenes.Keys),$first.Scene)
            Label="$($first.Hz) / $($first.Map) / $($scenes[$first.Scene])"
            N=$items.Count
            Base=@{}
            B8=@{}
            Slower=0
            Faster=0
            CountsDiffer=0
            Budget=1000/$first.Hz
        }
        foreach($policy in 'Base','B8'){
            foreach($key in $measures){
                # Never turn missing GPU samples into zeros or use fewer
                # passes for one side of the same comparison.
                $values=@(foreach($item in $items){
                    if($null -ne $item[$policy][$key]){$item[$policy][$key]}
                })
                $out[$policy][$key]=if($values.Count -eq $items.Count){Get-B8Median $values}
            }
        }
        foreach($item in $items){
            if($item.B8.FrameP95 -gt $item.Base.FrameP95){$out.Slower++}
            if($item.B8.FrameP95 -lt $item.Base.FrameP95){$out.Faster++}
            foreach($metric in 'Frames','Hits','Kits','DeathFrames'){
                if($item.B8[$metric] -ne $item.Base[$metric]){$out.CountsDiffer++;break}
            }
        }
        [pscustomobject]$out
    }
}
function New-B8Report([object[]]$records){
    $groups=@(Get-B8Groups $records|Sort-Object Hz,Map,Order)
    $slower=@($groups|Where-Object {$_.B8.FrameP95 -gt $_.Base.FrameP95})
    $faster=@($groups|Where-Object {$_.B8.FrameP95 -lt $_.Base.FrameP95})
    $tail=@($groups|Where-Object {$_.B8.FrameP99 -gt $_.Base.FrameP99})
    $skin=@($groups|Where-Object {$_.B8.SkinP95 -gt $_.Base.SkinP95})
    $unmatched=@($groups|Where-Object CountsDiffer -gt 0)
    $one=@($groups|Where-Object N -eq 1)
    $runs=($groups|Measure-Object -Property N -Sum).Sum/$scenes.Count
    '# B8 • Wydajność scen walki i lądowania'
    ''
    "Porównano $runs par przebiegów. Dla $($faster.Count) z $($groups.Count) kombinacji mapy, sceny i częstotliwości czas klatki P95 spadł, dla $($slower.Count) wzrósł. W pozostałych pomiarach pozostał bez zmian."
    ''
    foreach($hz in ($groups.Hz|Sort-Object -Unique)){
        $set=@($groups|Where-Object Hz -eq $hz)
        $before=@($set|Where-Object {$_.Base.FrameP95 -gt $_.Budget}).Count
        $after=@($set|Where-Object {$_.B8.FrameP95 -gt $_.Budget}).Count
        $worst=$set|Sort-Object {$_.B8.FrameP95} -Descending|Select-Object -First 1
        "- **$hz Hz** — powyżej progu $(Format-B8 $worst.Budget) ms dla P95 było $before → $after z $($set.Count) wyników. Najwyższe P95 po zmianie wyniosło $(Format-B8 $worst.B8.FrameP95) ms na mapie $($worst.Map) w scenie $($scenes[$worst.Scene])."
    }
    ''
    'Test renderował obraz poza ekranem na Windows, w DX11 z mobilną ścieżką gry, w rozdzielczości 1280 × 720, bez dźwięku. Symulacja działała ze stałym krokiem w trybie benchmark. Progi 33,33 i 16,67 ms odpowiadają 30 i 60 klatkom na sekundę. Wyniki nie potwierdzają płynności, temperatury ani zużycia energii na Androidzie.'
    ''
    '## Co wymaga uwagi'
    ''
    if($slower.Count){
        foreach($g in $slower){
            "- $($g.Label) — P95 wzrósł z $(Format-B8 $g.Base.FrameP95 3) do $(Format-B8 $g.B8.FrameP95 3) ms ($(Format-B8Change $g.Base.FrameP95 $g.B8.FrameP95)). Wzrost w $($g.Slower) z $($g.N) par."
        }
    }else{'- Żadna mediana P95 czasu klatki nie wzrosła.'}
    if($tail.Count){
        $peak=$tail|Sort-Object {$_.B8.FrameP99-$_.Base.FrameP99} -Descending|Select-Object -First 1
        "- Dłuższy czas klatki P99 odnotowano dla $($tail.Count) z $($groups.Count) wyników. Największy wzrost wystąpił w $($peak.Label) ($(Format-B8Pair $peak FrameP99 3) ms)."
    }
    if($skin.Count){"- Czas deformacji siatki P95 wzrósł w $($skin.Count) z $($groups.Count) wyników."}
    if($unmatched.Count){"- Liczba klatek, trafień, użyć apteczki lub klatek upadku różniła się przynajmniej w jednej parze dla $($unmatched.Count) wyników. Oznaczono je gwiazdką. Porównanie może obejmować różne obciążenie."}
    if($one.Count){"- W $($one.Count) wynikach dostępna była tylko jedna para. Nie pozwala to ocenić powtarzalności."}
    '- Małe różnice mogą wynikać z bieżącego obciążenia komputera. Liczba par ze wzrostem P95 pokazuje kierunek zmian w poszczególnych powtórzeniach.'
    ''
    '## Czasy klatek'
    ''
    'Strzałka oznacza wariant bazowy → B8. Każda liczba jest medianą wyników z powtórzeń dla danej mapy, częstotliwości i sceny. P95 i P99 opisują czasy, których nie przekroczyło odpowiednio 95% i 99% klatek pojedynczego przebiegu. Zmiana procentowa dotyczy median P95. Dodatnia oznacza dłuższą klatkę.'
    ''
    '| Hz / mapa / scena | Pary | Mediana ms | P95 ms | Zmiana P95 | P99 ms | Maks. ms |'
    '|---|---:|---:|---:|---:|---:|---:|'
    foreach($g in $groups){
        $marker=if($g.CountsDiffer){' ∗'}else{''}
        "| $($g.Label)$marker | $($g.N) | $(Format-B8Pair $g FrameMedian) | $(Format-B8Pair $g FrameP95) | $(Format-B8Change $g.Base.FrameP95 $g.B8.FrameP95) | $(Format-B8Pair $g FrameP99) | $(Format-B8Pair $g FrameMax) |"
    }
    ''
    '## Wątki, grafika i pamięć'
    ''
    'Czasy wątków i GPU mogą się nakładać. Kreska oznacza brak pełnej serii danych. Szczyt RAM dotyczy całego procesu Windows, więc ta sama wartość pojawia się przy każdej scenie z danego przebiegu.'
    ''
    '| Hz / mapa / scena | Gra P95 ms | Render P95 ms | GPU P95 ms | RAM maks. MiB | VRAM P95 MiB | Wywołania rysowania P95 |'
    '|---|---:|---:|---:|---:|---:|---:|'
    foreach($g in $groups){
        "| $($g.Label) | $(Format-B8Pair $g GameP95) | $(Format-B8Pair $g RenderP95) | $(Format-B8Pair $g GPUP95) | $(Format-B8Pair $g PeakMiB 1) | $(Format-B8Pair $g VRAMP95 1) | $(Format-B8Pair $g DrawsP95 1) |"
    }
    ''
    '## Animacja przeciwników'
    ''
    'Gra rysuje 24 dodatkowe modele przeciwników, efekty trafień i odrzutu, 12 animacji upadku oraz bossa z bliska w LOD0. Modele testowe pozostają poza logiką walki. Pomiary deformacji siatek rozpoczynają się po lądowaniu.'
    ''
    '| Hz / mapa / scena | Śr. ms | P95 ms | P99 ms | Śr. transfer KiB | Śr. aktualizacje | Maks. LOD0 | Szczyt danych siatek MiB | Maks. trójkąty aktualizacji |'
    '|---|---:|---:|---:|---:|---:|---:|---:|---:|'
    foreach($g in $groups){
        if($g.Scene -eq 'Landing'){continue}
        "| $($g.Label) | $(Format-B8Pair $g SkinMean 3) | $(Format-B8Pair $g SkinP95 3) | $(Format-B8Pair $g SkinP99 3) | $(Format-B8Pair $g UploadMean 1) | $(Format-B8Pair $g SkinnedMean 1) | $(Format-B8Pair $g DetailPeak 1) | $(Format-B8Pair $g RigPeakMiB 1) | $(Format-B8Pair $g TrianglesMax 1) |"
    }
    ''
    '## Kontrola obciążenia i zapisów'
    ''
    'Użycie apteczki wywołuje zapis gry w odizolowanym profilu. Wartości maksymalne w tabelach są medianami maksimów z przebiegów. Podczas lądowania pominięto pierwszą sekundę oraz liczniki walki.'
    ''
    '| Hz / mapa / scena | Klatki | Klatki upadku | Trafienia | Apteczki | Zapis maks. ms | Dekodowanie maks. ms |'
    '|---|---:|---:|---:|---:|---:|---:|'
    foreach($g in $groups){
        if($g.Scene -eq 'Landing'){
            "| $($g.Label) | $(Format-B8Pair $g Frames 1) | — | — | — | — | — |"
            continue
        }
        "| $($g.Label) | $(Format-B8Pair $g Frames 1) | $(Format-B8Pair $g DeathFrames 1) | $(Format-B8Pair $g Hits 1) | $(Format-B8Pair $g Kits 1) | $(Format-B8Pair $g SaveMax 3) | $(Format-B8Pair $g DecodeMax 3) |"
    }
}

if($SelfTest){
    $testRows=@(foreach($hz in 30,60){
        foreach($pass in 1,2){
            foreach($policy in 'Base','B8'){
                foreach($scene in $scenes.Keys){
                    $item=[ordered]@{Hz=$hz;Map=13;Pass=$pass;Policy=$policy;Scene=$scene}
                    foreach($field in $fields){$item[$field]='0'}
                    $item.Frames=120
                    $item.FrameMedian='8,25'
                    $item.FrameP95=if($policy -eq 'Base'){10+$pass}else{12+$pass}
                    $item.FrameP99=16
                    $item.FrameMax=18
                    $item.GPUP95=if($pass -eq 1){7}else{''}
                    $item.VRAMP95=''
                    [pscustomobject]$item
                }
            }
        }
    })
    $groups=@(Get-B8Groups $testRows)
    if($groups.Count -ne 10 -or $groups[0].N -ne 2 -or $groups[0].Base.FrameP95 -ne 11.5 -or
       $groups[0].B8.FrameP95 -ne 13.5 -or $groups[0].Slower -ne 2 -or $null -ne $groups[0].Base.GPUP95 -or
       $groups[0].Base.FrameMedian -ne 8.25 -or (Get-B8Median @(1,9,3)) -ne 3){throw 'SelfTest statistics'}
    $text=(New-B8Report $testRows) -join [Environment]::NewLine
    foreach($part in '11,50 → 13,50','+17,4%','30 / 13 / Tłum','60 / 13 / Boss','Wzrost w 2 z 2 par'){
        if(!$text.Contains($part)){throw "SelfTest report $part"}
    }
    foreach($row in $testRows){
        $row|Add-Member -NotePropertyMembers @{RigPeakMiB='34,5';TrianglesMax=120000}
        if($row.Policy -eq 'B8'){$row.FrameP99='17,5'}
    }
    $rich=(New-B8Report $testRows) -join [Environment]::NewLine
    foreach($part in '34,5 → 34,5','120000,0 → 120000,0','16,000 → 17,500'){
        if(!$rich.Contains($part)){throw "SelfTest extended $part"}
    }
    function Assert-B8Rejected($sample,[string]$reason){
        try{$null=Get-B8Groups $sample}catch{if($_.Exception.Message -like "$reason*"){return}; throw}
        throw "SelfTest rejection $reason"
    }
    Assert-B8Rejected ($testRows+@($testRows[0])) 'Duplikat'
    Assert-B8Rejected ($testRows|Select-Object -Skip 1) 'Niepełna para'
    Assert-B8Rejected ($testRows|Where-Object Scene -ne 'Fall') 'Brak sceny'
    $testRows[0].GameP95='NaN'
    Assert-B8Rejected $testRows 'Błędna wartość'
    'B8 PASS self-test'
    return
}
$target=$ExecutionContext.SessionState.Path.GetUnresolvedProviderPathFromPSPath($OutputFile)
if([IO.Path]::GetExtension($target) -ne '.md'){throw 'Wymagany plik docelowy .md'}
$rows=@(Import-Csv -LiteralPath (Join-Path $InputPath 'Stats.csv') -Encoding utf8)
$report=New-B8Report $rows
[void][IO.Directory]::CreateDirectory((Split-Path -Parent $target))
$report|Set-Content -LiteralPath $target -Encoding utf8
"Raport B8 zapisano w $target"
