# Generates crisp Phase 1 textures (ClockFace, IndianFlag, NeemLeaf RGBA, PalmFrond RGBA, WallAds, Hoardings)
# using built-in .NET PresentationCore/System.Drawing for razor-sharp Devanagari shaping & alpha masks.
Add-Type -AssemblyName System.Drawing
Add-Type -AssemblyName PresentationCore
Add-Type -AssemblyName PresentationFramework
Add-Type -AssemblyName WindowsBase

$OutDir = "F:\Projects\HazaribaghGaliz\Art\Export\Textures\Phase1Fix"
New-Item -ItemType Directory -Force -Path $OutDir | Out-Null

function Save-WpfCanvas {
    param([int]$W, [int]$H, [System.Windows.Media.DrawingVisual]$Vis, [string]$Path)
    $rtb = New-Object System.Windows.Media.Imaging.RenderTargetBitmap($W, $H, 96, 96, [System.Windows.Media.PixelFormats]::Pbgra32)
    $rtb.Render($Vis)
    $enc = New-Object System.Windows.Media.Imaging.PngBitmapEncoder
    $enc.Frames.Add([System.Windows.Media.Imaging.BitmapFrame]::Create($rtb))
    $fs = [System.IO.File]::Create($Path)
    $enc.Save($fs)
    $fs.Close()
    Write-Host "Saved $Path"
}

function New-Brush([string]$Hex) {
    return (New-Object System.Windows.Media.BrushConverter).ConvertFromString($Hex)
}

function Draw-TextCentered($dc, [string]$Text, [double]$X, [double]$Y, [double]$Size, [string]$ColorHex, [bool]$Bold=$true, [double]$MaxW=900, [string]$FontName="Nirmala UI") {
    $tf = New-Object System.Windows.Media.Typeface(
        (New-Object System.Windows.Media.FontFamily($FontName)),
        [System.Windows.FontStyles]::Normal,
        $(if ($Bold) { [System.Windows.FontWeights]::Bold } else { [System.Windows.FontWeights]::Normal }),
        [System.Windows.FontStretches]::Normal
    )
    $ft = New-Object System.Windows.Media.FormattedText(
        $Text,
        [System.Globalization.CultureInfo]::GetCultureInfo("hi-IN"),
        [System.Windows.FlowDirection]::LeftToRight,
        $tf, $Size, (New-Brush $ColorHex), 1.0
    )
    $ft.TextAlignment = [System.Windows.TextAlignment]::Center
    $ft.MaxTextWidth = $MaxW
    $dc.DrawText($ft, (New-Object System.Windows.Point(($X - $MaxW * 0.5), ($Y - $ft.Height * 0.5))))
}

# 1. T_ClockFace.png (1024x1024 vintage brass/cream Jhanda Chowk clock)
$vis = New-Object System.Windows.Media.DrawingVisual
$dc = $vis.RenderOpen()
$cx = 512.0; $cy = 512.0
$dc.DrawRectangle((New-Brush "#D8CCB2"), $null, (New-Object System.Windows.Rect(0, 0, 1024, 1024)))
$ringBrush = New-Object System.Windows.Media.RadialGradientBrush(
    ([System.Windows.Media.ColorConverter]::ConvertFromString("#F6EED9")),
    ([System.Windows.Media.ColorConverter]::ConvertFromString("#CFC09C"))
)
$penOuter = New-Object System.Windows.Media.Pen((New-Brush "#3B2F1B"), 26)
$dc.DrawEllipse($ringBrush, $penOuter, (New-Object System.Windows.Point($cx, $cy)), 480, 480)
$penBrass = New-Object System.Windows.Media.Pen((New-Brush "#8E6E30"), 10)
$dc.DrawEllipse($null, $penBrass, (New-Object System.Windows.Point($cx, $cy)), 452, 452)
$penInner = New-Object System.Windows.Media.Pen((New-Brush "#2B241A"), 6)
$dc.DrawEllipse($null, $penInner, (New-Object System.Windows.Point($cx, $cy)), 360, 360)
# 60 minute ticks
for ($i = 0; $i -lt 60; $i++) {
    $ang = ($i * 6.0 - 90.0) * [Math]::PI / 180.0
    $isHr = ($i % 5 -eq 0)
    $r1 = $(if ($isHr) { 398 } else { 420 })
    $r2 = 442
    $p1 = New-Object System.Windows.Point(($cx + [Math]::Cos($ang) * $r1), ($cy + [Math]::Sin($ang) * $r1))
    $p2 = New-Object System.Windows.Point(($cx + [Math]::Cos($ang) * $r2), ($cy + [Math]::Sin($ang) * $r2))
    $tp = New-Object System.Windows.Media.Pen((New-Brush "#241D14"), $(if ($isHr) { 14 } else { 5 }))
    $dc.DrawLine($tp, $p1, $p2)
}
# Roman numerals
$romans = @("XII","I","II","III","IV","V","VI","VII","VIII","IX","X","XI")
for ($i = 0; $i -lt 12; $i++) {
    $ang = ($i * 30.0 - 90.0) * [Math]::PI / 180.0
    $nx = $cx + [Math]::Cos($ang) * 305
    $ny = $cy + [Math]::Sin($ang) * 305
    Draw-TextCentered $dc $romans[$i] $nx $ny 74 "#1F1912" $true 200 "Georgia"
}
# Subtle crest text
Draw-TextCentered $dc "झंडा चौक" $cx 625 40 "#5A4424" $true 400 "Nirmala UI"
Draw-TextCentered $dc "HAZARIBAGH" $cx 385 28 "#5A4424" $true 400 "Georgia"
# Hands (10:10 iconic pose)
$hrAng = ((10 + 10/60.0) * 30.0 - 90.0) * [Math]::PI / 180.0
$minAng = (10 * 6.0 - 90.0) * [Math]::PI / 180.0
$hp = New-Object System.Windows.Media.Pen((New-Brush "#181410"), 26)
$hp.StartLineCap = [System.Windows.Media.PenLineCap]::Round
$hp.EndLineCap = [System.Windows.Media.PenLineCap]::Triangle
$dc.DrawLine($hp, (New-Object System.Windows.Point($cx, $cy)), (New-Object System.Windows.Point(($cx + [Math]::Cos($hrAng)*215), ($cy + [Math]::Sin($hrAng)*215))))
$mp = New-Object System.Windows.Media.Pen((New-Brush "#181410"), 16)
$mp.StartLineCap = [System.Windows.Media.PenLineCap]::Round
$mp.EndLineCap = [System.Windows.Media.PenLineCap]::Triangle
$dc.DrawLine($mp, (New-Object System.Windows.Point($cx, $cy)), (New-Object System.Windows.Point(($cx + [Math]::Cos($minAng)*335), ($cy + [Math]::Sin($minAng)*335))))
$dc.DrawEllipse((New-Brush "#9E782E"), (New-Object System.Windows.Media.Pen((New-Brush "#181410"), 6)), (New-Object System.Windows.Point($cx, $cy)), 26, 26)
$dc.Close()
Save-WpfCanvas 1024 1024 $vis "$OutDir\T_ClockFace.png"

# 2. T_IndianFlag.png (1024x682 Tricolour + 24-spoke Ashoka Chakra)
$vis = New-Object System.Windows.Media.DrawingVisual
$dc = $vis.RenderOpen()
$h3 = 682.0 / 3.0
$dc.DrawRectangle((New-Brush "#F47E20"), $null, (New-Object System.Windows.Rect(0, 0, 1024, $h3)))
$dc.DrawRectangle((New-Brush "#F2EFE8"), $null, (New-Object System.Windows.Rect(0, $h3, 1024, $h3)))
$dc.DrawRectangle((New-Brush "#138038"), $null, (New-Object System.Windows.Rect(0, ($h3*2), 1024, ($h3+2))))
$fx = 512.0; $fy = 341.0; $fr = 88.0
$cPen = New-Object System.Windows.Media.Pen((New-Brush "#14308A"), 10)
$dc.DrawEllipse($null, $cPen, (New-Object System.Windows.Point($fx, $fy)), $fr, $fr)
$dc.DrawEllipse((New-Brush "#14308A"), $null, (New-Object System.Windows.Point($fx, $fy)), 16, 16)
$sPen = New-Object System.Windows.Media.Pen((New-Brush "#14308A"), 4.2)
for ($i = 0; $i -lt 24; $i++) {
    $a = ($i * 15.0) * [Math]::PI / 180.0
    $dc.DrawLine($sPen,
        (New-Object System.Windows.Point(($fx + [Math]::Cos($a)*16), ($fy + [Math]::Sin($a)*16))),
        (New-Object System.Windows.Point(($fx + [Math]::Cos($a)*$fr), ($fy + [Math]::Sin($a)*$fr))))
}
$dc.Close()
Save-WpfCanvas 1024 682 $vis "$OutDir\T_IndianFlag.png"

# 3. T_LeafNeem.png (512x512 RGBA transparent pinnate neem cluster!)
$bmp = New-Object System.Drawing.Bitmap(512, 512, [System.Drawing.Imaging.PixelFormat]::Format32bppArgb)
$g = [System.Drawing.Graphics]::FromImage($bmp)
$g.SmoothingMode = [System.Drawing.Drawing2D.SmoothingMode]::AntiAlias
$g.Clear([System.Drawing.Color]::Transparent)
$rng = New-Object System.Random(42)
$twigPen = New-Object System.Drawing.Pen([System.Drawing.Color]::FromArgb(255, 84, 62, 36), 6)
# Draw 5 radiating compound leaf stems with paired lance-shaped neem leaflets
$stems = @(
    @{ x1=256; y1=480; x2=256; y2=70;  n=8 },
    @{ x1=256; y1=390; x2=90;  y2=180; n=6 },
    @{ x1=256; y1=390; x2=422; y2=180; n=6 },
    @{ x1=256; y1=300; x2=110; y2=100; n=5 },
    @{ x1=256; y1=300; x2=402; y2=100; n=5 },
    @{ x1=256; y1=440; x2=70;  y2=320; n=5 },
    @{ x1=256; y1=440; x2=442; y2=320; n=5 }
)
foreach ($st in $stems) {
    $dx = $st.x2 - $st.x1; $dy = $st.y2 - $st.y1
    $ang = [Math]::Atan2($dy, $dx)
    $g.DrawLine($twigPen, $st.x1, $st.y1, $st.x2, $st.y2)
    for ($k = 1; $k -le $st.n; $k++) {
        $t = $k / ($st.n + 0.5)
        $px = $st.x1 + $dx * $t
        $py = $st.y1 + $dy * $t
        foreach ($side in @(-1, 1)) {
            $la = $ang + $side * (0.95 + ($rng.NextDouble() * 0.25))
            $llen = 58 + $rng.Next(26)
            $lwid = 19 + $rng.Next(8)
            $r = 46 + $rng.Next(38)
            $gr = 96 + $rng.Next(52)
            $b = 26 + $rng.Next(20)
            $leafBrush = New-Object System.Drawing.SolidBrush([System.Drawing.Color]::FromArgb(255, $r, $gr, $b))
            $veinPen = New-Object System.Drawing.Pen([System.Drawing.Color]::FromArgb(140, 110, 155, 60), 1.5)
            $state = $g.Save()
            $g.TranslateTransform($px, $py)
            $g.RotateTransform($la * 180.0 / [Math]::PI)
            $pts = @(
                (New-Object System.Drawing.PointF(0, 0)),
                (New-Object System.Drawing.PointF(($llen * 0.35), (-$lwid))),
                (New-Object System.Drawing.PointF(($llen * 0.72), (-$lwid * 0.65))),
                (New-Object System.Drawing.PointF($llen, 0)),
                (New-Object System.Drawing.PointF(($llen * 0.72), ($lwid * 0.65))),
                (New-Object System.Drawing.PointF(($llen * 0.35), $lwid))
            )
            $g.FillClosedCurve($leafBrush, $pts)
            $g.DrawLine($veinPen, 2, 0, ($llen - 6), 0)
            $g.Restore($state)
        }
    }
}
$g.Dispose()
$bmp.Save("$OutDir\T_LeafNeem.png", [System.Drawing.Imaging.ImageFormat]::Png)
$bmp.Dispose()
Write-Host "Saved $OutDir\T_LeafNeem.png"

# 4. T_LeafPalm.png (512x1024 RGBA transparent serrated palm frond!)
$bmp = New-Object System.Drawing.Bitmap(512, 1024, [System.Drawing.Imaging.PixelFormat]::Format32bppArgb)
$g = [System.Drawing.Graphics]::FromImage($bmp)
$g.SmoothingMode = [System.Drawing.Drawing2D.SmoothingMode]::AntiAlias
$g.Clear([System.Drawing.Color]::Transparent)
$rng = New-Object System.Random(101)
$spinePen = New-Object System.Drawing.Pen([System.Drawing.Color]::FromArgb(255, 108, 122, 46), 12)
$g.DrawLine($spinePen, 256, 1000, 256, 36)
for ($y = 920; $y -ge 55; $y -= 26) {
    $t = (960 - $y) / 905.0
    $span = [Math]::Sin($t * [Math]::PI) * 238 + 24
    foreach ($side in @(-1, 1)) {
        $r = 44 + $rng.Next(40)
        $gr = 104 + $rng.Next(48)
        $b = 28 + $rng.Next(22)
        $br = New-Object System.Drawing.SolidBrush([System.Drawing.Color]::FromArgb(255, $r, $gr, $b))
        $tipX = 256 + $side * $span
        $tipY = $y - 34 - ($t * 36)
        $pts = @(
            (New-Object System.Drawing.PointF(256, ($y + 7))),
            (New-Object System.Drawing.PointF((256 + $side * $span * 0.48), ($y - 20))),
            (New-Object System.Drawing.PointF($tipX, $tipY)),
            (New-Object System.Drawing.PointF((256 + $side * $span * 0.48), ($y - 1)))
        )
        $g.FillPolygon($br, $pts)
    }
}
$g.Dispose()
$bmp.Save("$OutDir\T_LeafPalm.png", [System.Drawing.Imaging.ImageFormat]::Png)
$bmp.Dispose()
Write-Host "Saved $OutDir\T_LeafPalm.png"

# 5. Weathered Hindi Wall Ads (invented brands!)
function Make-SignTexture([string]$File, [string]$BgHex, [string]$BorderHex, [string]$Title, [string]$Sub, [string]$TitleCol, [string]$SubCol) {
    $vis = New-Object System.Windows.Media.DrawingVisual
    $dc = $vis.RenderOpen()
    $dc.DrawRectangle((New-Brush $BgHex), $null, (New-Object System.Windows.Rect(0, 0, 1024, 512)))
    $dc.DrawRectangle($null, (New-Object System.Windows.Media.Pen((New-Brush $BorderHex), 22)), (New-Object System.Windows.Rect(16, 16, 992, 480)))
    $dc.DrawRectangle($null, (New-Object System.Windows.Media.Pen((New-Brush $TitleCol), 4)), (New-Object System.Windows.Rect(38, 38, 948, 436)))
    Draw-TextCentered $dc $Title 512 205 112 $TitleCol $true 900 "Nirmala UI"
    Draw-TextCentered $dc $Sub 512 360 44 $SubCol $true 900 "Nirmala UI"
    $dc.Close()
    Save-WpfCanvas 1024 512 $vis "$OutDir\$File"
}

Make-SignTexture "T_WallAd_1.png" "#D8CEB2" "#9E3B2E" "दामोदर सीमेंट" "मज़बूत निर्माण · हज़ारीबाग़ 2172" "#8B1F16" "#2D2A24"
Make-SignTexture "T_WallAd_2.png" "#B9C9B6" "#2A5838" "रांची गोल्ड चाय" "हर सुबह ताज़ी · 1985 से भरोसेमंद" "#1D3F26" "#5E3219"
Make-SignTexture "T_Hoarding_1.png" "#162038" "#00D4E8" "ई-ऑटो 2172" "झंडा चौक से स्टेशन मात्र ₹25 · साफ़ हवा" "#FFD24A" "#E6F7FF"
Make-SignTexture "T_Hoarding_2.png" "#351A3B" "#FF4DA6" "झील रेज़िडेंसी" "2172 स्मार्ट घर · कैनरी हिल व्यू" "#FFFFFF" "#FFD1EC"
