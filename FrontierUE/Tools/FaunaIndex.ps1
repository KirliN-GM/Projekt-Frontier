# Visual QA via the cooked BGRA atlas. Run node Tools/Creature.test.cjs --report first.
using namespace System.Drawing
using namespace System.Drawing.Imaging
using namespace System.Drawing.Drawing2D
$ErrorActionPreference='Stop'
Add-Type -AssemblyName System.Drawing
$root=Split-Path -Parent $PSScriptRoot
$report="$root/Saved/Fauna"
$models=Get-Content -LiteralPath "$report/manifest.json" -Raw -Encoding UTF8 | ConvertFrom-Json
$bytes=[IO.File]::ReadAllBytes("$root/Content/FrontierData/Fauna/Guide.bin")
if ($models.Count -ne 48 -or $bytes.Length -ne 12582912) {throw 'Bad atlas or manifest length'}
$surface=[Bitmap]::new(1796,2760)
$atlas=[Bitmap]::new(1536,2048,[PixelFormat]::Format32bppArgb)
$graphics=[Graphics]::FromImage($surface)
$graphics.TextRenderingHint=[System.Drawing.Text.TextRenderingHint]::AntiAliasGridFit
$graphics.SmoothingMode=[SmoothingMode]::HighQuality
$bold=[Font]::new('Segoe UI',21,[FontStyle]::Bold,[GraphicsUnit]::Pixel)
$small=[Font]::new('Consolas',17,[FontStyle]::Regular,[GraphicsUnit]::Pixel)
$number=[Font]::new('Consolas',19,[FontStyle]::Bold,[GraphicsUnit]::Pixel)
$title=[Font]::new('Segoe UI',47,[FontStyle]::Bold,[GraphicsUnit]::Pixel)
$ink=[SolidBrush]::new([Color]::FromArgb(242,247,252))
$quiet=[SolidBrush]::new([Color]::FromArgb(168,189,207))
$teal=[SolidBrush]::new([Color]::FromArgb(95,222,215))
$gold=[SolidBrush]::new([Color]::FromArgb(241,183,103))
$blue=[SolidBrush]::new([Color]::FromArgb(138,190,244))
$shadow=[SolidBrush]::new([Color]::FromArgb(55,0,0,0))
try {
    $data=$atlas.LockBits([Rectangle]::new(0,0,1536,2048),[ImageLockMode]::WriteOnly,[PixelFormat]::Format32bppArgb)
    try { [Runtime.InteropServices.Marshal]::Copy($bytes,0,$data.Scan0,$bytes.Length) } finally { $atlas.UnlockBits($data) }
    $graphics.Clear([Color]::FromArgb(7,14,24))
    $graphics.DrawString("P R O J E C T   F R O N T I E R    /    B 7",$small,$teal,39,29)
    $graphics.DrawString("Bestiariusz",$title,$ink,34,49)
    $graphics.DrawString("28 PRZECIWNIKÓW",$number,$blue,1088,68)
    $graphics.DrawString("20 BOSSÓW",$number,$gold,1312,68)
    $graphics.DrawString("6 NOWYCH GATUNKÓW",$number,$teal,1524,68)
    $graphics.DrawString("Wśród bossów uwzględniono cztery gatunki rangi 3 i archiwalną mapę 16.",$small,$quiet,1088,96)
    foreach($m in $models){
        $id=[int]$m.id
        $x=38+($id%6)*288
        $y=144+[int][Math]::Floor($id/6)*319
        $fill=if($m.boss){$gold}elseif($id -ge 42){$teal}else{$blue}
        $rect=[Rectangle]::new($x,$y,278,308)
        $shade=[LinearGradientBrush]::new($rect,[Color]::FromArgb(38,54,70),[Color]::FromArgb(15,27,42),90.0)
        $grid=[Pen]::new([Color]::FromArgb(19,$fill.Color))
        try {
            $graphics.FillRectangle($shade,$rect)
            $graphics.FillRectangle($fill,$x,$y,33,3)
            $graphics.DrawString(('{0:00}' -f $id),$small,$fill,($x+9),($y+8))
            foreach($s in 1..3) { $graphics.DrawEllipse($grid,($x+139-34*$s),($y+128-34*$s),(68*$s),(68*$s)) }
            $graphics.FillEllipse($shadow,($x+81),($y+222),116,12)
            $graphics.DrawImage($atlas,[Rectangle]::new(($x+20),($y+7),238,238),[Rectangle]::new((256*($id%6)),(256*[int][Math]::Floor($id/6)),256,256),[GraphicsUnit]::Pixel)
            $graphics.DrawString($m.pl,$bold,$ink,($x+13),($y+239))
            $type=if ($id -eq 41){'ARCHIWUM'}elseif($m.boss){'BOSS'}elseif($id -ge 42){'NOWY'}else{'MOB'}
            $graphics.DrawString($type,$small,$fill,($x+15),($y+273))
            $graphics.DrawString(('{0} △' -f $m.LOD0),$small,$quiet,($x+171),($y+273))
        } finally { $grid.Dispose(); $shade.Dispose() }
    }
    $graphics.DrawString("Render CPU z geometrii 3D  •  pierwsza klatka spoczynkowa  •  liczba trójkątów LOD0  •  wielkość dopasowana do kadru",$small,$quiet,38,2710)
    $surface.Save("$report/Bestiariusz-B7.png",[ImageFormat]::Png)
} finally {
    foreach ($object in @($graphics,$surface,$atlas,$bold,$small,$number,$title,$ink,$quiet,$teal,$gold,$blue,$shadow)) { $object.Dispose() }
}
