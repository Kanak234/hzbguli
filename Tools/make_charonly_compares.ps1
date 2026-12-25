# Composes Before (v2.0.1 Voxel people) vs After (v2.1-characters Low-Poly people ONLY) side-by-side PNGs
Add-Type -AssemblyName System.Drawing
$root = "F:\Projects\HazaribaghGaliz"
$outDir = "$root\Docs\char_only\compare"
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
$aBrush = New-Object System.Drawing.SolidBrush([System.Drawing.Color]::FromArgb(120, 240, 175))

foreach ($item in $map) {
  $ap = "$root\Docs\city8\$($item.idx).png"
  if ($item.store -ne "") {
    $bp = "$root\Docs\store_shots\$($item.store)"
    if ((Test-Path $bp) -and (Test-Path $ap)) {
      $bi = [System.Drawing.Image]::FromFile($bp)
      $ai = [System.Drawing.Image]::FromFile($ap)
      $bmp = New-Object System.Drawing.Bitmap(1928, 582)
      $g = [System.Drawing.Graphics]::FromImage($bmp)
      $g.Clear([System.Drawing.Color]::FromArgb(16, 18, 26))
      $g.InterpolationMode = [System.Drawing.Drawing2D.InterpolationMode]::HighQualityBicubic
      $g.DrawImage($bi, 0,   42, 960, 540)
      $g.DrawImage($ai, 968, 42, 960, 540)
      $g.DrawString("BEFORE (v2.0.1 Voxel People) | $($item.label)", $font, $bBrush, 16, 10)
      $g.DrawString("AFTER (v2.1-characters Low-Poly ONLY) | $($item.label)", $font, $aBrush, 984, 10)
      $out = "$outDir\cmp_$($item.store)"
      $bmp.Save($out, [System.Drawing.Imaging.ImageFormat]::Png)
      $g.Dispose(); $bmp.Dispose(); $bi.Dispose(); $ai.Dispose()
      Write-Host "SAVED $out"
    }
  }
}
