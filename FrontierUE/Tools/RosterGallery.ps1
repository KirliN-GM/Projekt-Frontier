# Local offline review of real CheckWindows frames. Never copies game profiles or logs.
[CmdletBinding()]
param([string]$InputRoot,[string]$Destination)
$ErrorActionPreference='Stop'
$root=Split-Path -Parent $PSScriptRoot
if (!$InputRoot) {$InputRoot=Join-Path $root 'Saved\WindowsQA\Roster'}
if (!$Destination) {$Destination=Join-Path $root 'Builds\Windows\QA-UE\Roster'}
$names='Zwiadowca','Szturmowiec','Medyk','Technik','Tytan','Taran'
$codes='Pathfinder','Vanguard','Lifeline','Relay','Bulwark','Breacher'
$maps=(Get-Content -LiteralPath "$root\Content\FrontierData\Campaign.json" -Raw -Encoding UTF8|ConvertFrom-Json).maps
$script:frames=[Collections.Generic.List[object]]::new()
function Add-ReviewFrame([string]$path,[string]$tag,[string]$title){
    $source=Get-Item -LiteralPath "$InputRoot\$path"
    if($source.Length -lt 4096 -or $source.Extension -ne '.png'){throw "Missing render $path"}
    $script:frames.Add([pscustomobject]@{Source=$source.FullName;Name=($tag+'-'+$source.Name)})
    $url='Frames/'+$tag+'-'+$source.Name
    return '<a href="'+$url+'"><img loading="lazy" decoding="async" width="1280" height="720" src="'+$url+'" alt="'+$title+'"><span>'+$title+'</span></a>'
}
$sections=[ordered]@{}
foreach($pair in 'Detal|SuitsFinal|Detail','Cała postać|SuitsFinal|','Pancerz i moduły|FittedFinal|Detail','Ilustracje|SuitsFinal|Art'){
    $label,$folder,$suffix=$pair.Split('|')
    $sections[$label]=foreach($i in 0..5){
        Add-ReviewFrame "$folder\$($codes[$i])$suffix.png" $folder $names[$i]
    }
}
foreach($pair in 'Zza ramienia|Shoulder','Z góry|Top','Z oczu|Eyes'){
    $label,$camera=$pair.Split('|')
    $sections[$label]=foreach($i in 1..15){
        $folder=if($i -in 3,5,6,9,10){'Landing'}else{'Tour'+('A','B','C')[($i-1)%3]}
        $mapName=[Net.WebUtility]::HtmlEncode($maps[$i-1].namePL)
        Add-ReviewFrame "$folder\Saved\Screenshots\Windows\Map$i-$camera.png" 'Field' ('{0:00} · {1}' -f $i,$mapName)
    }
}
$sections['Akcje']=foreach($i in 1..6){
    foreach($pose in 'Extract','Insert','Power'){
        $detail=@{Extract='wyjęcie';Insert='załadowanie';Power='umiejętność'}[$pose]
        Add-ReviewFrame "ActionFinal\Saved\Screenshots\Windows\Map$i-Shoulder-$pose.png" 'Action' "$($names[$i-1]) · $detail"
    }
}
if($frames.Count -ne 87 -or @($frames.Name|Sort-Object -Unique).Count -ne 87){throw 'Incomplete or duplicate frames'}
[void][IO.Directory]::CreateDirectory("$Destination\Frames")
foreach($frame in $frames){Copy-Item -LiteralPath $frame.Source -Destination "$Destination\Frames\$($frame.Name)" -Force}
$pages=foreach($key in $sections.Keys){
    $index=[array]::IndexOf(@($sections.Keys),$key)
    $checked=if($index -eq 0){' checked'}else{''}
    '<input type="radio" name="tab" id="t'+$index+'"'+$checked+'><label for="t'+$index+'">'+$key+'</label><section aria-label="'+$key+'">'+($sections[$key] -join [Environment]::NewLine)+'</section>'
}
$html=@'
<!doctype html>
<html lang="pl"><meta charset="UTF-8"><meta name="viewport" content="width=device-width,initial-scale=1">
<title>Frontier · Przegląd wersji 25.12.2026</title>
<style>
*{box-sizing:border-box} body{background:#0b141f;color:#f1f7fc;font:16px/1.5 "Segoe UI",sans-serif;max-width:1760px;margin:auto;padding:3vw}
header{border-left:4px solid #60f6d5;padding-left:22px;margin-bottom:26px}small{color:#60f6d5;letter-spacing:2px;font-weight:600}
h1{font-size:clamp(24px,3vw,42px);margin:7px 0 0;letter-spacing:-.03em}p{color:#bfd2e1;margin:6px 0}
main{display:flex;flex-wrap:wrap;gap:8px}input{position:absolute;opacity:0;width:1px;height:1px}
label{cursor:pointer;padding:9px 16px;background:#1a293a;border-radius:4px;color:#d9e7f1;font-weight:600}
input:checked+label{background:#60f6d5;color:#09262a}label:hover{background:#304964}
section{order:10;display:none;grid-template-columns:repeat(3,minmax(0,1fr));gap:18px;width:100%;margin-top:16px}
input:checked+label+section{display:grid}input:focus-visible+label,a:focus-visible{outline:2px solid white;outline-offset:3px}
a{display:block;color:inherit;text-decoration:none;background:#142230;border:1px solid #243b4e;border-radius:6px;overflow:hidden}
a:hover{border-color:#60f6d5}img{display:block;width:100%;height:auto;aspect-ratio:16/9}
span{display:block;padding:12px 16px;font-weight:600}span:after{content:"↗";float:right;color:#60f6d5}
@media(max-width:1100px){section{grid-template-columns:1fr 1fr}}@media(max-width:650px){section{grid-template-columns:1fr}label{font-size:14px;padding:8px 11px}}
</style>
<body><header><small>PROJECT FRONTIER &nbsp; / &nbsp; UE 5.9 &nbsp; / &nbsp; 25.12.2026</small>
<h1>Postacie i kampania</h1><p>6 klas · 15 map · 3 kamery</p>
<p>Kliknij kadr, aby zobaczyć pełny rozmiar. W zakładce „Ilustracje” znajdziesz portrety z menu. Pozostałe kadry pokazują modele 3D w grze na Windows.</p></header>
<main>@@PAGES@@</main></body></html>
'@
[IO.File]::WriteAllText("$Destination\Podglad.html",$html.Replace('@@PAGES@@',($pages -join [Environment]::NewLine)),[Text.Encoding]::UTF8)
"Verified $($frames.Count) images in $($sections.Count) sections"
