# Composes Before/After & 3-Palette (Morning | Evening | Night) comparison PNGs using .NET System.Drawing
Add-Type -AssemblyName System.Drawing
$root = "F:\Projects\HazaribaghGaliz"
$outDir = "$root\Docs\lowpoly\compare"
New-Item -ItemType Directory -Force -Path $outDir | Out-Null

$map = @(
  @{ idx="01_jhanda_chowk"; store="03_jhanda_chowk.png"; label="Jhanda Chowk" },
  @{ idx="02_bus_stand";    store="";                    label="Bus Stand" },
  @{ idx="03_jheel";        store="04_jheel.png";        label="Hazaribagh Jheel" },
  @{ idx="04_canary_hill";  store="05_canary_hill.png";  label="Canary Hill" },
  @{ idx="05_bara_bazar";   store="02_bara_bazar.png";   label="Bara Bazar" },
  @{ idx="06_matwari";      store="";                    label="Matwari Crossing" },
  @{ idx="07_village";      store="";                    label="Village Outskirts" },
  @{ idx="08_highway";      store="";                    label="Highway" }
)

$font = New-Object System.Drawing.Font("Segoe UI", 14, [System.Drawing.FontStyle]::Bold)
$bBrush = New-Object System.Drawing.SolidBrush([System.Drawing.Color]::FromArgb(240, 240, 250))
$mBrush = New-Object System.Drawing.SolidBrush([System.Drawing.Color]::FromArgb(255, 224, 102))
$eBrush = New-Object System.Drawing.SolidBrush([System.Drawing.Color]::FromArgb(255, 160, 72))
$nBrush = New-Object System.Drawing.SolidBrush([System.Drawing.Color]::FromArgb(196, 132, 255))

foreach ($item in $map) {
  $name = $item.idx
  $mPath = "$root\Docs\lowpoly\palettes\morning\$name.png"
  $ePath = "$root\Docs\lowpoly\palettes\evening\$name.png"
  $nPath = "$root\Docs\lowpoly\palettes\night\$name.png"

  if ((Test-Path $mPath) -and (Test-Path $ePath) -and (Test-Path $nPath)) {
    $mi = [System.Drawing.Image]::FromFile($mPath)
    $ei = [System.Drawing.Image]::FromFile($ePath)
    $ni = [System.Drawing.Image]::FromFile($nPath)
    $bmp = New-Object System.Drawing.Bitmap(1940, 404)
    $g = [System.Drawing.Graphics]::FromImage($bmp)
    $g.Clear([System.Drawing.Color]::FromArgb(16, 18, 26))
    $g.InterpolationMode = [System.Drawing.Drawing2D.InterpolationMode]::HighQualityBicubic
    $g.DrawImage($mi, 0,    40, 640, 360)
    $g.DrawImage($ei, 650,  40, 640, 360)
    $g.DrawImage($ni, 1300, 40, 640, 360)
    $g.DrawString("MORNING (Soft Yellow) | $($item.label)", $font, $mBrush, 12, 9)
    $g.DrawString("EVENING (Orange + Turquoise) | $($item.label)", $font, $eBrush, 662, 9)
    $g.DrawString("NIGHT (Indigo + Magenta Neon) | $($item.label)", $font, $nBrush, 1312, 9)
    $out = "$outDir\palettes_$name.png"
    $bmp.Save($out, [System.Drawing.Imaging.ImageFormat]::Png)
    $g.Dispose(); $bmp.Dispose(); $mi.Dispose(); $ei.Dispose(); $ni.Dispose()
    Write-Host "SAVED $out"
  }

  if ($item.store -ne "") {
    $bPath = "$root\Docs\store_shots\$($item.store)"
    if ((Test-Path $bPath) -and (Test-Path $ePath)) {
      $bi = [System.Drawing.Image]::FromFile($bPath)
      $ei = [System.Drawing.Image]::FromFile($ePath)
      $bmp = New-Object System.Drawing.Bitmap(1928, 582)
      $g = [System.Drawing.Graphics]::FromImage($bmp)
      $g.Clear([System.Drawing.Color]::FromArgb(16, 18, 26))
      $g.InterpolationMode = [System.Drawing.Drawing2D.InterpolationMode]::HighQualityBicubic
      $g.DrawImage($bi, 0,   42, 960, 540)
      $g.DrawImage($ei, 968, 42, 960, 540)
      $g.DrawString("BEFORE (v2.0 Voxel) | $($item.label)", $font, $bBrush, 16, 10)
      $g.DrawString("AFTER (v2.1 Low-Poly + Evening Retro-Future) | $($item.label)", $font, $eBrush, 984, 10)
      $out = "$outDir\cmp_$($item.store)"
      $bmp.Save($out, [System.Drawing.Imaging.ImageFormat]::Png)
      $g.Dispose(); $bmp.Dispose(); $bi.Dispose(); $ei.Dispose()
      Write-Host "SAVED $out"
    }
  }
}
