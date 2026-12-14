# Texturas de la cancha del club en el modo carrera (barrio_gf.py): casas del barrio, alambrado, cartel del club
# pintado a mano, letrero y pantalla con el escudo de Manager Creadores (el de ui_final.ps1).
#
#   powershell -ExecutionPolicy Bypass -File tools/blender/texturas_barrio.ps1
$ErrorActionPreference = 'Stop'
Add-Type -AssemblyName System.Drawing
$root = Resolve-Path "$PSScriptRoot\..\.."
$dir = "$root\data\media\objects\stadiums\barrio"
New-Item -ItemType Directory -Force $dir | Out-Null

# colores y escudo de ui_final.ps1 (se toman de ahí para que sean siempre los mismos)
$ui = Get-Content "$root\tools\creadores\ui_final.ps1" -Encoding UTF8
$from = ($ui | Select-String -Pattern '^function C\(' ).LineNumber - 1
$to = ($ui | Select-String -Pattern '^\$TEXT = ').LineNumber - 1
. ([scriptblock]::Create(($ui[$from..$to] -join "`n")))
$l0 = ($ui | Select-String -Pattern '^function Logo').LineNumber - 1
$l1 = ($ui | Select-String -Pattern '^function Backdrop').LineNumber - 2
. ([scriptblock]::Create(($ui[$l0..$l1] -join "`n")))

function New-Canvas($w, $h, $bg) {
  $bmp = New-Object System.Drawing.Bitmap $w, $h, ([System.Drawing.Imaging.PixelFormat]::Format32bppArgb)
  $g = [System.Drawing.Graphics]::FromImage($bmp)
  $g.SmoothingMode = 'AntiAlias'; $g.TextRenderingHint = 'AntiAliasGridFit'; $g.InterpolationMode = 'HighQualityBicubic'
  $g.Clear($bg)
  return $bmp, $g
}
function Col2($hex) { [System.Drawing.ColorTranslator]::FromHtml("#$hex") }
function Save($bmp, $g, $name) { $g.Dispose(); $bmp.Save("$dir\$name", [System.Drawing.Imaging.ImageFormat]::Png); $bmp.Dispose() }
function Fill($g, $color, $x, $y, $w, $h) { $b = New-Object System.Drawing.SolidBrush $color; $g.FillRectangle($b, $x, $y, $w, $h); $b.Dispose() }
function Text($g, $text, $font, $size, $color, $cx, $cy, $style = 'Bold') {
  $f = New-Object System.Drawing.Font $font, $size, ([System.Drawing.FontStyle]$style), ([System.Drawing.GraphicsUnit]::Pixel)
  $b = New-Object System.Drawing.SolidBrush $color
  $sf = New-Object System.Drawing.StringFormat; $sf.Alignment = 'Center'; $sf.LineAlignment = 'Center'
  $g.DrawString($text, $f, $b, [float]$cx, [float]$cy, $sf)
  $f.Dispose(); $b.Dispose()
}
$rnd = New-Object System.Random 1906

# --- Casas del barrio (512 x 256 = 8 m x 4 m de frente): revoque pintado, ventana con reja o persiana, puerta ---
$walls = @('e8dcc0', 'c9d8c5', 'f0c9a0', 'd8d8d8', 'b9cde0', 'e6b8b0')
for ($k = 0; $k -lt $walls.Count; $k++) {
  ($bmp, $g) = New-Canvas 512 256 (Col2 $walls[$k])
  for ($i = 0; $i -lt 900; $i++) {   # revoque gastado
    $a = $rnd.Next(6, 22); $c = [System.Drawing.Color]::FromArgb($a, 60, 50, 40)
    Fill $g $c ($rnd.Next(0, 512)) ($rnd.Next(0, 256)) ($rnd.Next(2, 9)) ($rnd.Next(2, 9))
  }
  Fill $g ([System.Drawing.Color]::FromArgb(70, 40, 30, 20)) 0 236 512 20                       # zócalo sucio
  Fill $g (Col2 '8a8478') 0 0 512 10                                                             # borde del techo
  $doorX = if ($k % 2) { 40 } else { 400 }
  Fill $g (Col2 ('6b4a2e', '2f4f6f', '7a2e2e', '3d5a3a')[$k % 4]) $doorX 96 72 160                # puerta
  Fill $g (Col2 'c8b060') ($doorX + 58) 176 6 6
  $winX = if ($k % 2) { 200 } else { 120 }
  foreach ($wx in @($winX, ($winX + 150))) {
    Fill $g (Col2 'f2f2f2') ($wx - 6) 74 112 92
    Fill $g (Col2 '2c3a44') $wx 80 100 80                                                         # vidrio
    if (($k + $wx) % 3) { for ($y = 80; $y -lt 160; $y += 8) { Fill $g (Col2 ('7d6a55', 'a7a7a7')[$k % 2]) $wx $y 100 5 } }   # persiana
    else { for ($x = $wx; $x -le $wx + 100; $x += 16) { Fill $g (Col2 '222222') $x 80 3 80 } }   # reja
  }
  Save $bmp $g "casa_$k.png"
}

# --- Alambrado olímpico (256 x 256 = 2 m x 2 m): rombos de alambre galvanizado sobre transparente ---
($bmp, $g) = New-Canvas 256 256 ([System.Drawing.Color]::FromArgb(0, 90, 95, 100))
$pen = New-Object System.Drawing.Pen ([System.Drawing.Color]::FromArgb(235, 175, 180, 184)), 2.2
for ($i = -16; $i -le 16; $i++) {
  $g.DrawLine($pen, [float]($i * 16), 0, [float]($i * 16 + 256), 256)
  $g.DrawLine($pen, [float]($i * 16), 256, [float]($i * 16 + 256), 0)
}
Save $bmp $g 'alambrado.png'

# --- Cartel del club pintado a mano en la pared del vestuario (1024 x 256) ---
($bmp, $g) = New-Canvas 1024 256 (Col2 'f4f1e8')
Fill $g (Col2 '1d3f8a') 0 0 1024 22; Fill $g (Col2 '1d3f8a') 0 234 1024 22
Text $g 'CLUB SOCIAL Y DEPORTIVO' 'Impact' 64 (Col2 '1d3f8a') 512 88 'Regular'
Text $g 'BIENVENIDOS AL BARRIO' 'Impact' 54 (Col2 'b8262b') 512 172 'Regular'
Save $bmp $g 'cartel_club.png'

# --- Letrero de la platea (2048 x 128) ---
($bmp, $g) = New-Canvas 2048 128 (C 10 11 15)
Fill $g $GOLD 0 0 2048 6; Fill $g $GOLD 0 122 2048 6
Text $g 'MANAGER  CREADORES' 'Bahnschrift' 92 $GOLD_LIGHT 1024 64
Save $bmp $g 'letrero.png'

# --- Pantalla gigante (1024 x 512): el escudo y el nombre ---
($bmp, $g) = New-Canvas 1024 512 (C 8 9 13)
$glow = New-Object System.Drawing.Drawing2D.GraphicsPath; $glow.AddEllipse(212, -40, 600, 520)
$pg = New-Object System.Drawing.Drawing2D.PathGradientBrush $glow
$pg.CenterColor = C 212 167 58 70; $pg.SurroundColors = @([System.Drawing.Color]::FromArgb(0, 8, 9, 13)); $g.FillPath($pg, $glow)
Logo $g 512 200 300
Text $g 'MANAGER CREADORES' 'Bahnschrift' 60 $GOLD_LIGHT 512 420
Fill $g (C 40 42 48) 0 0 1024 10; Fill $g (C 40 42 48) 0 502 1024 10; Fill $g (C 40 42 48) 0 0 10 512; Fill $g (C 40 42 48) 1014 0 10 512
Save $bmp $g 'pantalla.png'

# --- Bandera del club arriba de la platea (256 x 128): negra y dorada ---
($bmp, $g) = New-Canvas 256 128 (C 15 16 22)
Fill $g $GOLD 0 52 256 24
Save $bmp $g 'bandera.png'
Write-Output "Texturas del barrio listas"
