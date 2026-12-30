$scenes=@('','Landing','Crowd','Impact','Fall','Boss')
function Get-B8Value([double[]]$numbers,[int]$quantile){
    if(!$numbers.Count){return $null}
    if(!$quantile){return [math]::Round(($numbers|Measure-Object -Average).Average,4)}
    [array]::Sort($numbers)
    [math]::Round($numbers[[int][math]::Ceiling($numbers.Count*$quantile/100.0)-1],4)
}
function Read-B8Stats($csv,$peak,$rate,$rep,$arm){
    $stream=[IO.File]::OpenText($csv)
    $cache=@{}
    try {
        # UE appends counters on first use. Older rows legitimately have
        # fewer columns. The final header precedes the metadata trailer.
        $columns=(Get-Content -LiteralPath $csv -Tail 2)[0].Split(',')
        $first=$stream.ReadLine().Split(',')
        if(($first -join ',') -cne ($columns[0..($first.Count-1)] -join ',')){throw 'Invalid CSV column order'}
        $idx=@{}
        foreach($key in @('FrameTime','GameThreadTime','RenderThreadTime','GPUTime','GPUMem/LocalUsedMB','RHI/DrawCalls',
            'Phase','SceneMs','Hits','Used','SaveMs','SkinMs','DecodeMs','UploadKiB','Skinned','Detail','DeathSkins','Drawn','Tris','DecodedMiB')){
            $at=[array]::IndexOf($columns,$key)
            if($at -lt 0){$at=[array]::IndexOf($columns,"FrontierB8/$key")}
            if($at -lt 0 -and $key -notin @('GPUTime','GPUMem/LocalUsedMB')){throw "Unavailable counter $key in $csv"}
            if($at -ge 0){$idx[$key]=$at}
        }
        foreach($i in 1..5){
            $cache[$i]=@{}
            foreach($key in $idx.Keys){$cache[$i][$key]=[Collections.Generic.List[double]]::new()}
        }
        $flight=0
        while(!$stream.EndOfStream){
            $line=$stream.ReadLine()
            if(!$line -or $line[0] -eq '['){continue}
            $cells=$line.Split(',')
            if($cells.Count -gt $columns.Count -or $cells[0] -eq $columns[0]){continue}
            $i=[int][double]$cells[$idx.Phase]
            if($i -lt 1 -or $i -gt 5){continue}
            if($i -eq 1){$flight++;if($flight -le $rate){continue}}
            if($i -eq 5 -and [double]$cells[$idx.SceneMs] -ge 15000){continue}
            foreach($key in $idx.Keys){
                $v=[double]$cells[$idx[$key]]
                if(![double]::IsFinite($v)){throw "Nonfinite $key"}
                $cache[$i][$key].Add($v)
            }
        }
    }finally{$stream.Dispose()}
    foreach($i in 1..5){
        $c=$cache[$i]
        if($c.FrameTime.Count -lt $rate*2){throw "Too few $($scenes[$i]) frames in $csv"}
        $row=[ordered]@{Hz=$rate;Map=$Map;Pass=$rep;Policy=$arm;Scene=$scenes[$i];Frames=$c.FrameTime.Count;PeakMiB=[math]::Round($peak/1MB,1)}
        $stats=[ordered]@{FrameMedian='FrameTime,50';FrameP95='FrameTime,95';FrameP99='FrameTime,99';FrameMax='FrameTime,100';
            GameP95='GameThreadTime,95';RenderP95='RenderThreadTime,95';GPUP95='GPUTime,95';VRAMP95='GPUMem/LocalUsedMB,95';
            DrawsP95='RHI/DrawCalls,95';SkinMean='SkinMs,0';SkinP95='SkinMs,95';SkinP99='SkinMs,99';UploadMean='UploadKiB,0';
            SkinnedMean='Skinned,0';DetailPeak='Detail,100';SaveMax='SaveMs,100';DecodeMax='DecodeMs,100';RigPeakMiB='DecodedMiB,100';TrianglesMax='Tris,100'}
        foreach($k in $stats.Keys){
            $key,$n=$stats[$k].Split(',')
            $row[$k]=Get-B8Value $c[$key] $n
            if($k -in 'GPUP95','VRAMP95' -and $row[$k] -le 0){$row[$k]=$null}
        }
        $row.Hits=[int]($c.Hits|Measure-Object -Sum).Sum
        $row.Kits=[int]($c.Used|Measure-Object -Sum).Sum
        $row.DeathFrames=@($c.DeathSkins|Where-Object {$_ -gt 0}).Count
        if($row.FrameMedian -le 0 -or $row.DrawsP95 -le 0 -or
            ($i -eq 2 -and (Get-B8Value $c.Drawn 50) -lt 24) -or
            ($i -eq 3 -and ($row.Hits -lt 240 -or $row.Kits -ne 4 -or $row.SaveMax -le 0)) -or
            ($i -eq 4 -and !$row.DeathFrames) -or
            ($i -eq 5 -and ($row.DetailPeak -lt 1 -or $row.TrianglesMax -lt 120000))){
            throw "Missing $($scenes[$i]) stress case $($row|ConvertTo-Json -Compress)"
        }
        [pscustomobject]$row
    }
}
