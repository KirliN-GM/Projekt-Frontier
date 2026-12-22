# Render the guide's actual BGRA sprites with their map IDs for visual QA.
using namespace System.Drawing
using namespace System.Drawing.Imaging
using namespace System.Drawing.Drawing2D
$ErrorActionPreference='Stop'
Add-Type -AssemblyName System.Drawing
$root=Split-Path -Parent $PSScriptRoot
$maps=(Get-Content -LiteralPath "$root/Content/FrontierData/Campaign.json" -Raw -Encoding UTF8|ConvertFrom-Json).maps
$bytes=[IO.File]::ReadAllBytes("$root/Content/FrontierData/CreatureCards.bin")
if ($maps.Count -ne 16 -or $bytes.Length -ne 11010048) {throw 'Bad atlas or campaign length'}
$surface=[Bitmap]::new(1312,1480)
$atlas=[Bitmap]::new(1536,1792,[PixelFormat]::Format32bppArgb)
$graphics=[Graphics]::FromImage($surface)
$graphics.TextRenderingHint=[System.Drawing.Text.TextRenderingHint]::AntiAliasGridFit
$graphics.InterpolationMode=[InterpolationMode]::HighQualityBicubic
$graphics.SmoothingMode=[SmoothingMode]::HighQuality
$bold=[Font]::new('Segoe UI',23,[FontStyle]::Bold,[GraphicsUnit]::Pixel)
$small=[Font]::new('Consolas',17,[FontStyle]::Regular,[GraphicsUnit]::Pixel)
$title=[Font]::new('Segoe UI',39,[FontStyle]::Bold,[GraphicsUnit]::Pixel)
$ink=[SolidBrush]::new([Color]::FromArgb(242,247,252))
$quiet=[SolidBrush]::new([Color]::FromArgb(153,176,195))
$lime=[SolidBrush]::new([Color]::FromArgb(90,230,212))
try {
    $data=$atlas.LockBits([Rectangle]::new(0,0,1536,1792),[ImageLockMode]::WriteOnly,[PixelFormat]::Format32bppArgb)
    try { [Runtime.InteropServices.Marshal]::Copy($bytes,0,$data.Scan0,$bytes.Length) } finally { $atlas.UnlockBits($data) }
    $graphics.Clear([Color]::FromArgb(6,13,22))
    $graphics.DrawString("P R O J E C T   F R O N T I E R   /   B E S T I A R I U S Z",$small,$lime,37,29)
    $graphics.DrawString("Bossowie kampanii",$title,$ink,34,52)
    $graphics.DrawString("MODELE 3D    /    MAPY 01—16",$small,$quiet,1002,75)
    foreach($map in $maps){
        $n=[int]$map.id-1
        $x=38+($n%4)*312
        $y=131+[int][Math]::Floor($n/4)*326
        $id=26+$n
        $c=$map.accentRGBA
        $tint=[Color]::FromArgb($c[0],$c[1],$c[2])
        $fill=[SolidBrush]::new($tint)
        $rect=[Rectangle]::new($x,$y,299,312)
        $shade=[LinearGradientBrush]::new($rect,[Color]::FromArgb(21,37,51),[Color]::FromArgb(12,23,35),90.0)
        $grid=[Pen]::new([Color]::FromArgb(22,$tint))
        try {
            $graphics.FillRectangle($shade,$rect)
            $graphics.FillRectangle($fill,$x,$y,48,3)
            foreach($s in 1..3) { $graphics.DrawEllipse($grid,($x+149-35*$s),($y+125-35*$s),(70*$s),(70*$s)) }
            $graphics.DrawImage($atlas,[Rectangle]::new(($x+37),($y+9),225,225),[Rectangle]::new((256*($id%6)),(256*[int][Math]::Floor($id/6)),256,256),[GraphicsUnit]::Pixel)
            $graphics.DrawString(('{0:00}  /  {1}' -f $map.id,$map.namePL.ToUpperInvariant()),$small,$fill,($x+14),($y+237))
            $graphics.DrawString($map.bossPL,$bold,$ink,($x+13),($y+263))
        } finally { $fill.Dispose(); $grid.Dispose(); $shade.Dispose() }
    }
    $graphics.DrawString("Karty modeli  •  render CPU  •  geometria z kampanii Unity",$small,$quiet,38,1445)
    $surface.Save("$root/Docs/Bossowie.png",[ImageFormat]::Png)
} finally {
    foreach ($object in @($graphics,$surface,$atlas,$bold,$small,$title,$ink,$quiet,$lime)) { $object.Dispose() }
}
