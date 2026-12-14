# Texturas del estadio de Maldonado Creadores: carteles de sponsors, trapos, banderas, letrero y escudo de los palcos,
# y fachadas de la ciudad. Las usa bombonera_gf.py; los carteles van a media/textures/adboards_creadores (el partido
# los reparte por las vallas).
#
#   powershell -ExecutionPolicy Bypass -File tools/blender/texturas_creadores.ps1

$ErrorActionPreference = 'Stop'
Add-Type -AssemblyName System.Drawing
$root = Resolve-Path "$PSScriptRoot\..\.."
$stadium = "$root\data\media\objects\stadiums\bombonera"
$ads = "$root\data\media\textures\adboards_creadores"
New-Item -ItemType Directory -Force $stadium, $ads | Out-Null

$crest = [System.Drawing.Image]::FromFile("$root\data\databases\default\images_teams\creadores\maldonado_creadores\maldonado_creadores_logo.png")
$rgb = [System.Drawing.Image]::FromFile("$PSScriptRoot\logos\rgb_creaciones.jpg")
$user = [System.Drawing.Image]::FromFile("$PSScriptRoot\logos\user.jpg")
# Recorta el margen vacío de las imágenes de los logos.
function Crop($img, $x, $y, $w, $h) {
  $b = New-Object System.Drawing.Bitmap $w, $h
  $g = [System.Drawing.Graphics]::FromImage($b)
  $g.DrawImage($img, (New-Object System.Drawing.Rectangle 0, 0, $w, $h), $x, $y, $w, $h, [System.Drawing.GraphicsUnit]::Pixel)
  $g.Dispose(); $img.Dispose()
  return $b
}
$rgb = Crop $rgb 80 120 1225 590
$user = Crop $user 120 180 1120 450

function Col($hex) { [System.Drawing.ColorTranslator]::FromHtml("#$hex") }
$NAVY = Col '1a1c33'; $CREAM = Col 'f0e2c4'; $ORANGE = Col 'f0902a'; $GOLD = Col 'd9a640'

function New-Canvas($w, $h, $bg) {
  $bmp = New-Object System.Drawing.Bitmap $w, $h, ([System.Drawing.Imaging.PixelFormat]::Format32bppArgb)
  $g = [System.Drawing.Graphics]::FromImage($bmp)
  $g.SmoothingMode = 'AntiAlias'; $g.InterpolationMode = 'HighQualityBicubic'; $g.TextRenderingHint = 'AntiAliasGridFit'
  $g.Clear($bg)
  return $bmp, $g
}
function Save($bmp, $g, $path) { $g.Dispose(); $bmp.Save($path, [System.Drawing.Imaging.ImageFormat]::Png); $bmp.Dispose() }
function Fill($g, $color, $x, $y, $w, $h) { $b = New-Object System.Drawing.SolidBrush $color; $g.FillRectangle($b, $x, $y, $w, $h); $b.Dispose() }
# Imagen escalada para que entre en el alto h, con el centro en cx; devuelve el ancho.
function Put($g, $img, $cx, $cy, $h) { $w = $img.Width * $h / $img.Height; $g.DrawImage($img, [float]($cx - $w / 2), [float]($cy - $h / 2), [float]$w, [float]$h); return $w }
function Text($g, $text, $font, $size, $color, $cx, $cy) {
  $f = New-Object System.Drawing.Font $font, $size, ([System.Drawing.FontStyle]::Regular), ([System.Drawing.GraphicsUnit]::Pixel)
  $b = New-Object System.Drawing.SolidBrush $color
  $s = $g.MeasureString($text, $f)
  $g.DrawString($text, $f, $b, [float]($cx - $s.Width / 2), [float]($cy - $s.Height / 2))
  $f.Dispose(); $b.Dispose()
  return $s.Width
}
$FONT = 'Impact'

# --- Carteles de las vallas: 2048 x 128 (16:1, como las vallas de 16 m x 1 m) ---
($bmp, $g) = New-Canvas 2048 128 ([System.Drawing.Color]::White)
for ($i = 0; $i -lt 4; $i++) { Put $g $rgb (256 + $i * 512) 60 116 | Out-Null }
Fill $g (Col 'e53935') 0 118 683 10; Fill $g (Col '43a047') 683 118 682 10; Fill $g (Col '1e88e5') 1365 118 683 10
Save $bmp $g "$ads\rgb_creaciones.png"

($bmp, $g) = New-Canvas 2048 128 (Col '111111')
for ($i = 0; $i -lt 2; $i++) {
  $x = $i * 1024
  Put $g $user ($x + 200) 62 110 | Out-Null
  Text $g "Centro de Impresi$([char]0x00F3)n Digital" $FONT 50 ([System.Drawing.Color]::White) ($x + 660) 62 | Out-Null
}
Save $bmp $g "$ads\user.png"

($bmp, $g) = New-Canvas 2048 128 $NAVY
Fill $g $ORANGE 0 116 2048 12
for ($i = 0; $i -lt 2; $i++) {
  $x = $i * 1024
  Put $g $crest ($x + 110) 60 116 | Out-Null
  Text $g 'MALDONADO CREADORES' $FONT 92 $CREAM ($x + 610) 58 | Out-Null
}
Save $bmp $g "$ads\maldonado_creadores.png"

# --- Trapos para las barandas (512 x 256, se cuelgan de 6 x 3 m) ---
($bmp, $g) = New-Canvas 512 256 $CREAM
Fill $g $NAVY 12 12 488 232
Put $g $crest 256 128 220 | Out-Null
Save $bmp $g "$stadium\trapo_escudo.png"

($bmp, $g) = New-Canvas 512 256 $NAVY
Fill $g $CREAM 0 86 512 84
Fill $g $ORANGE 0 226 512 30
Text $g 'MALDONADO' $FONT 92 $NAVY 256 126 | Out-Null
Save $bmp $g "$stadium\trapo_maldonado.png"

($bmp, $g) = New-Canvas 512 256 $ORANGE
Fill $g $NAVY 0 0 512 22; Fill $g $NAVY 0 234 512 22
Text $g 'CREADORES' $FONT 110 $NAVY 256 126 | Out-Null
Save $bmp $g "$stadium\trapo_creadores.png"

($bmp, $g) = New-Canvas 512 256 $CREAM
Text $g 'VAMOS' $FONT 80 $NAVY 256 72 | Out-Null
Text $g 'MALDONADO' $FONT 96 $ORANGE 256 170 | Out-Null
Save $bmp $g "$stadium\trapo_vamos.png"

# --- Bandera de los mástiles (256 x 128): franjas del club y el escudo ---
($bmp, $g) = New-Canvas 256 128 $NAVY
Fill $g $CREAM 0 43 256 42
Fill $g $ORANGE 0 100 256 28
Put $g $crest 128 64 110 | Out-Null
Save $bmp $g "$stadium\bandera.png"

# --- Letrero de los palcos (2048 x 128) y escudo grande (512 x 512, fondo transparente) ---
($bmp, $g) = New-Canvas 2048 128 $NAVY
Fill $g $GOLD 0 0 2048 8; Fill $g $GOLD 0 120 2048 8
Put $g $crest 120 64 112 | Out-Null; Put $g $crest 1928 64 112 | Out-Null
Text $g 'ESTADIO EL FARO  -  MALDONADO CREADORES' $FONT 86 $CREAM 1024 62 | Out-Null
Save $bmp $g "$stadium\letrero.png"

($bmp, $g) = New-Canvas 512 512 ([System.Drawing.Color]::Transparent)
Put $g $crest 256 256 508 | Out-Null
Save $bmp $g "$stadium\escudo.png"

# --- Fachadas de la ciudad (256 x 512 = 12 m x 24 m: 4 ventanas por 8 pisos) ---
$rand = New-Object System.Random 7
$facades = @(
  @('fachada_blanca', 'ebe7df', '3b4a5e'),
  @('fachada_beige', 'd8c39d', '4a4238'),
  @('fachada_gris', 'a9adb3', '2f3a48'),
  @('fachada_vidrio', '7f97ad', '35506b')
)
foreach ($f in $facades) {
  ($bmp, $g) = New-Canvas 256 512 (Col $f[1])
  $win = Col $f[2]
  for ($floor = 0; $floor -lt 8; $floor++) {
    for ($c = 0; $c -lt 4; $c++) {
      $shade = $rand.Next(-18, 18)
      $wc = [System.Drawing.Color]::FromArgb([Math]::Max(0, [Math]::Min(255, $win.R + $shade)), [Math]::Max(0, [Math]::Min(255, $win.G + $shade)), [Math]::Max(0, [Math]::Min(255, $win.B + $shade)))
      if ($f[0] -eq 'fachada_vidrio') { Fill $g $wc ($c * 64 + 2) ($floor * 64 + 4) 60 56 }
      else { Fill $g $wc ($c * 64 + 14) ($floor * 64 + 16) 36 36 }
    }
    Fill $g ([System.Drawing.Color]::FromArgb(40, 0, 0, 0)) 0 ($floor * 64 + 60) 256 4  # losa
  }
  Save $bmp $g "$stadium\$($f[0]).png"
}

$crest.Dispose(); $rgb.Dispose(); $user.Dispose()
Write-Output "Texturas listas"
