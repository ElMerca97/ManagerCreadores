# Texturas del Estadio La Torre (inspirado en el Centenario de Montevideo, sin dueño): letrero, la torre de hormigón
# con sus ranuras, la bandera de la torre, trapos de la liga y las fachadas de la ciudad (las de El Faro). Las usa
# torre_gf.py; los trapos y banderas de cada hinchada los pinta el juego.
#
#   powershell -ExecutionPolicy Bypass -File tools/blender/texturas_torre.ps1
$ErrorActionPreference = 'Stop'
Add-Type -AssemblyName System.Drawing
$root = Resolve-Path "$PSScriptRoot\..\.."
$stadium = "$root\data\media\objects\stadiums\torre"
New-Item -ItemType Directory -Force $stadium | Out-Null

function Col($hex) { [System.Drawing.ColorTranslator]::FromHtml("#$hex") }
$CELESTE = Col '4aa8dc'; $NAVY = Col '13233f'; $WHITE = Col 'f4f4f4'; $GOLD = Col 'd4a73a'

function New-Canvas($w, $h, $bg) {
  $bmp = New-Object System.Drawing.Bitmap $w, $h, ([System.Drawing.Imaging.PixelFormat]::Format32bppArgb)
  $g = [System.Drawing.Graphics]::FromImage($bmp)
  $g.SmoothingMode = 'AntiAlias'; $g.TextRenderingHint = 'AntiAliasGridFit'
  $g.Clear($bg)
  return $bmp, $g
}
function Save($bmp, $g, $path) { $g.Dispose(); $bmp.Save($path, [System.Drawing.Imaging.ImageFormat]::Png); $bmp.Dispose() }
function Fill($g, $color, $x, $y, $w, $h) { $b = New-Object System.Drawing.SolidBrush $color; $g.FillRectangle($b, $x, $y, $w, $h); $b.Dispose() }
function Text($g, $text, $size, $color, $cx, $cy) {
  $f = New-Object System.Drawing.Font 'Impact', $size, ([System.Drawing.FontStyle]::Regular), ([System.Drawing.GraphicsUnit]::Pixel)
  $b = New-Object System.Drawing.SolidBrush $color
  $s = $g.MeasureString($text, $f)
  $g.DrawString($text, $f, $b, [float]($cx - $s.Width / 2), [float]($cy - $s.Height / 2))
  $f.Dispose(); $b.Dispose()
}

# --- Letrero entre la platea y la bandeja alta (2048 x 128) ---
($bmp, $g) = New-Canvas 2048 128 $NAVY
Fill $g $CELESTE 0 0 2048 6; Fill $g $CELESTE 0 122 2048 6
Text $g 'ESTADIO LA TORRE' 96 $WHITE 1024 62
Save $bmp $g "$stadium\letrero.png"

# --- La torre (256 x 256 = 4 m x 4 m): hormigón claro con una ranura horizontal oscura por piso ---
($bmp, $g) = New-Canvas 256 256 (Col 'c9c6bd')
Fill $g (Col 'b5b2a9') 0 0 256 8
Fill $g (Col '2a2d33') 40 96 176 70
Fill $g (Col 'a19e96') 40 166 176 8
Save $bmp $g "$stadium\torre.png"

# --- Bandera de la torre (256 x 128): franjas blancas y celestes ---
($bmp, $g) = New-Canvas 256 128 $WHITE
for ($i = 0; $i -lt 4; $i++) { Fill $g $CELESTE 0 (16 + $i * 28) 256 14 }
Save $bmp $g "$stadium\bandera.png"

# --- Trapos de la liga para los laterales (512 x 256) ---
($bmp, $g) = New-Canvas 512 256 $CELESTE
Fill $g $WHITE 0 0 512 20; Fill $g $WHITE 0 236 512 20
Text $g 'CREADORES' 110 $NAVY 256 128
Save $bmp $g "$stadium\trapo_creadores.png"
($bmp, $g) = New-Canvas 512 256 $NAVY
Text $g 'LA TORRE' 80 $GOLD 256 72
Text $g 'CREADORES' 104 $WHITE 256 172
Save $bmp $g "$stadium\trapo_torre.png"

# --- Fachadas de la ciudad: las mismas de El Faro ---
foreach ($f in 'fachada_blanca', 'fachada_beige', 'fachada_gris', 'fachada_vidrio') {
  Copy-Item "$root\data\media\objects\stadiums\bombonera\$f.png" "$stadium\$f.png" -Force
}
Write-Output "Texturas La Torre listas"
