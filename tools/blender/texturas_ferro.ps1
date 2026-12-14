# Texturas del estadio La Estación (estilo Campeón del Siglo, sin dueño): letras pintadas en las butacas, trapos de la
# liga, letrero y fachadas grises. Las usa siglo_gf.py; los trapos y banderas de cada hinchada los pinta el juego.
#
#   powershell -ExecutionPolicy Bypass -File tools/blender/texturas_ferro.ps1

$ErrorActionPreference = 'Stop'
Add-Type -AssemblyName System.Drawing
$root = Resolve-Path "$PSScriptRoot\..\.."
$stadium = "$root\data\media\objects\stadiums\siglo"
New-Item -ItemType Directory -Force $stadium | Out-Null

function Col($hex) { [System.Drawing.ColorTranslator]::FromHtml("#$hex") }
$GREEN = Col '7a2230'; $NEON = Col 'd4a73a'; $BLACK = Col '141414'; $WHITE = Col 'f4f4f4'   # bordó y dorado
$CLEAR = [System.Drawing.Color]::Transparent

function New-Canvas($w, $h, $bg) {
  $bmp = New-Object System.Drawing.Bitmap $w, $h, ([System.Drawing.Imaging.PixelFormat]::Format32bppArgb)
  $g = [System.Drawing.Graphics]::FromImage($bmp)
  $g.SmoothingMode = 'AntiAlias'; $g.InterpolationMode = 'HighQualityBicubic'; $g.TextRenderingHint = 'AntiAliasGridFit'
  $g.Clear($bg)
  return $bmp, $g
}
function Save($bmp, $g, $path) { $g.Dispose(); $bmp.Save($path, [System.Drawing.Imaging.ImageFormat]::Png); $bmp.Dispose() }
function Fill($g, $color, $x, $y, $w, $h) { $b = New-Object System.Drawing.SolidBrush $color; $g.FillRectangle($b, $x, $y, $w, $h); $b.Dispose() }
function Put($g, $img, $cx, $cy, $h) { $w = $img.Width * $h / $img.Height; $g.DrawImage($img, [float]($cx - $w / 2), [float]($cy - $h / 2), [float]$w, [float]$h); return $w }
# Texto estirado para llenar w x h (las letras de las tribunas son altas y angostas, como en el Campeón del Siglo).
function Stretch($g, $text, $color, $x, $y, $w, $h) {
  $f = New-Object System.Drawing.Font 'Impact', 200, ([System.Drawing.FontStyle]::Regular), ([System.Drawing.GraphicsUnit]::Pixel)
  $path = New-Object System.Drawing.Drawing2D.GraphicsPath
  $path.AddString($text, $f.FontFamily, 0, 200, (New-Object System.Drawing.PointF 0, 0), [System.Drawing.StringFormat]::GenericTypographic)
  $r = $path.GetBounds()
  $m = New-Object System.Drawing.Drawing2D.Matrix
  $m.Translate($x, $y); $m.Scale($w / $r.Width, $h / $r.Height); $m.Translate(-$r.X, -$r.Y)
  $path.Transform($m)
  $b = New-Object System.Drawing.SolidBrush $color
  $g.FillPath($b, $path)
  $b.Dispose(); $path.Dispose(); $f.Dispose()
}
function Text($g, $text, $size, $color, $cx, $cy) {
  $f = New-Object System.Drawing.Font 'Impact', $size, ([System.Drawing.FontStyle]::Regular), ([System.Drawing.GraphicsUnit]::Pixel)
  $b = New-Object System.Drawing.SolidBrush $color
  $s = $g.MeasureString($text, $f)
  $g.DrawString($text, $f, $b, [float]($cx - $s.Width / 2), [float]($cy - $s.Height / 2))
  $f.Dispose(); $b.Dispose()
}

# --- Letras pintadas en las tribunas (se apoyan sobre la pendiente de las butacas) ---
foreach ($l in @(@('letras_estacion', "LA ESTACI$([char]0x00D3)N", 2048, 256), @('letras_creadores', 'CREADORES', 2048, 320))) {
  ($bmp, $g) = New-Canvas $l[2] $l[3] $GREEN  # bloque bordó con letras blancas, como los bloques de letras del Campeón del Siglo
  Stretch $g $l[1] $WHITE 8 8 ($l[2] - 16) ($l[3] - 16)
  Save $bmp $g "$stadium\$($l[0]).png"
}
# --- Trapos de la liga (512 x 256) ---
($bmp, $g) = New-Canvas 512 256 $GREEN
Fill $g $WHITE 0 0 512 20; Fill $g $WHITE 0 236 512 20
Text $g 'CREADORES' 110 $WHITE 256 128
Save $bmp $g "$stadium\trapo_creadores.png"

($bmp, $g) = New-Canvas 512 256 $WHITE
Text $g 'VAMOS' 80 $BLACK 256 72
Text $g 'CREADORES' 104 $GREEN 256 172
Save $bmp $g "$stadium\trapo_vamos.png"

# --- Letrero sobre la platea (2048 x 128) ---
($bmp, $g) = New-Canvas 2048 128 $BLACK
Fill $g $NEON 0 0 2048 6; Fill $g $NEON 0 122 2048 6
Text $g "ESTADIO LA ESTACI$([char]0x00D3)N" 96 $WHITE 1024 62
Save $bmp $g "$stadium\letrero.png"

# --- Fachada de la tribuna principal (256 x 256 = 8 m x 8 m): hormigón gris con ventanales y marcos blancos ---
($bmp, $g) = New-Canvas 256 256 (Col '8d9298')
Fill $g (Col 'c9ccd0') 0 0 256 14
Fill $g (Col '2b3440') 18 40 100 190; Fill $g (Col '2b3440') 138 40 100 190
Fill $g (Col 'e8e8e8') 18 130 100 6; Fill $g (Col 'e8e8e8') 138 130 100 6
Fill $g (Col '6e7378') 0 242 256 14
Save $bmp $g "$stadium\fachada.png"

Write-Output "Texturas La Estacion listas"
