# Estilo de los menús tomando como referencia los FIFA / FC recientes: fondo de "arena" verde con haces de luz, paneles
# de vidrio, barra de título arriba, barra de ayudas abajo con las teclas dibujadas, LOCAL / VISITA en vertical a los
# costados y estrellas de valoración. Va después de ui_final.ps1 y menu_estilo.js (pisa su backgrounds\black.png).
# Escribe en data/media/menu y copia a out/media/menu. Uso: powershell -NoProfile -ExecutionPolicy Bypass -File menu_fifa.ps1
Add-Type -AssemblyName System.Drawing
$ErrorActionPreference = 'Stop'
$root = Split-Path (Split-Path $PSScriptRoot)
$dst = Join-Path $root 'data\media\menu'

function C($r, $g, $b, $a = 255) { [System.Drawing.Color]::FromArgb($a, $r, $g, $b) }
function New-Canvas($w, $h) {
  $bmp = New-Object System.Drawing.Bitmap $w, $h, ([System.Drawing.Imaging.PixelFormat]::Format32bppArgb)
  $g = [System.Drawing.Graphics]::FromImage($bmp)
  $g.SmoothingMode = 'AntiAlias'; $g.TextRenderingHint = 'AntiAliasGridFit'; $g.InterpolationMode = 'HighQualityBicubic'
  $g.Clear([System.Drawing.Color]::Transparent)
  return @($bmp, $g)
}
function Save($bmp, $g, $rel, $jpg = $false) {
  $g.Dispose(); $path = Join-Path $dst $rel
  if ($jpg) {
    $codec = [System.Drawing.Imaging.ImageCodecInfo]::GetImageEncoders() | Where-Object { $_.MimeType -eq 'image/jpeg' }
    $p = New-Object System.Drawing.Imaging.EncoderParameters 1
    $p.Param[0] = New-Object System.Drawing.Imaging.EncoderParameter ([System.Drawing.Imaging.Encoder]::Quality), ([long]90)
    $bmp.Save($path, $codec, $p)
  } else { $bmp.Save($path, [System.Drawing.Imaging.ImageFormat]::Png) }
  $bmp.Dispose()
  Write-Output "ok $rel"
}
function Font($size) {
  try { return New-Object System.Drawing.Font('Bahnschrift', [float]$size, [System.Drawing.FontStyle]::Bold, [System.Drawing.GraphicsUnit]::Pixel) }
  catch { return New-Object System.Drawing.Font('Segoe UI', [float]$size, [System.Drawing.FontStyle]::Bold, [System.Drawing.GraphicsUnit]::Pixel) }
}
function RoundRect($x, $y, $w, $h, $r) {
  $p = New-Object System.Drawing.Drawing2D.GraphicsPath; $d = $r * 2
  $p.AddArc($x, $y, $d, $d, 180, 90); $p.AddArc($x + $w - $d, $y, $d, $d, 270, 90)
  $p.AddArc($x + $w - $d, $y + $h - $d, $d, $d, 0, 90); $p.AddArc($x, $y + $h - $d, $d, $d, 90, 90)
  $p.CloseFigure(); return $p
}
# franja vertical en degradé (las texturas de 4 px de ancho se estiran a lo ancho)
function VGrad($rel, $h, $c1, $c2) {
  $c = New-Canvas 4 $h
  $b = New-Object System.Drawing.Drawing2D.LinearGradientBrush (New-Object System.Drawing.Rectangle 0, -1, 4, ($h + 2)), $c1, $c2, 90
  $c[1].FillRectangle($b, 0, 0, 4, $h); Save $c[0] $c[1] $rel
}

# ---------- fondo: arena verde con haces de luz, formas angulosas y piso que refleja ----------
$W = 1920; $H = 1080
$c = New-Canvas $W $H; $g = $c[1]
$b = New-Object System.Drawing.Drawing2D.LinearGradientBrush (New-Object System.Drawing.Rectangle 0, 0, $W, $H), (C 12 88 70), (C 3 26 22), 90
$g.FillRectangle($b, 0, 0, $W, $H)
# resplandor arriba al centro
$p = New-Object System.Drawing.Drawing2D.GraphicsPath; $p.AddEllipse(-200, -700, ($W + 400), 1500)
$pg = New-Object System.Drawing.Drawing2D.PathGradientBrush $p; $pg.CenterColor = (C 60 205 150 150); $pg.SurroundColors = @((C 60 205 150 0))
$g.FillPath($pg, $p)
# formas angulosas grandes, como las del fondo del FC (vidrio apenas más claro)
$shapes = @(
  @(@(260, 0), @(980, 0), @(620, 560), @(-100, 560)),
  @(@(1180, 0), @(1920, 0), @(1920, 380), @(1520, 640)),
  @(@(700, 300), @(1300, 300), @(1550, 820), @(450, 820))
)
foreach ($s in $shapes) {
  $pts = $s | ForEach-Object { New-Object System.Drawing.PointF ([float]$_[0]), ([float]$_[1]) }
  $g.FillPolygon((New-Object System.Drawing.SolidBrush (C 140 255 210 14)), [System.Drawing.PointF[]]$pts)
  $g.DrawPolygon((New-Object System.Drawing.Pen (C 170 255 220 34), 2), [System.Drawing.PointF[]]$pts)
}
# haces de luz desde arriba
foreach ($beam in @(@(560, -260, 18), @(960, -300, 0), @(1360, -260, -18), @(240, -200, 32), @(1680, -200, -32))) {
  $cx = $beam[0]; $ang = $beam[2]
  $st = $g.Save(); $g.TranslateTransform($cx, 0); $g.RotateTransform($ang)
  # tres capas, de la más ancha y tenue a la más angosta: el borde queda difuso
  foreach ($layer in @(@(2.2, 7), @(1.5, 9), @(0.9, 12))) {
    $k = $layer[0]
    $bb = New-Object System.Drawing.Drawing2D.LinearGradientBrush (New-Object System.Drawing.Rectangle -300, 0, 600, 1100), (C 220 255 235 $layer[1]), (C 220 255 235 0), 90
    $g.FillPolygon($bb, [System.Drawing.PointF[]]@((New-Object System.Drawing.PointF (-24 * $k), 0), (New-Object System.Drawing.PointF (24 * $k), 0), (New-Object System.Drawing.PointF (120 * $k), 1100), (New-Object System.Drawing.PointF (-120 * $k), 1100)))
  }
  $g.Restore($st)
}
# piso: más oscuro, con la línea del horizonte encendida y el nombre del juego apenas marcado
$floorY = 830
$fb = New-Object System.Drawing.Drawing2D.LinearGradientBrush (New-Object System.Drawing.Rectangle 0, ($floorY - 1), $W, ($H - $floorY + 2)), (C 4 40 33 235), (C 1 12 10 255), 90
$g.FillRectangle($fb, 0, $floorY, $W, $H - $floorY)
$lb = New-Object System.Drawing.Drawing2D.LinearGradientBrush (New-Object System.Drawing.Rectangle 0, 0, $W, 4), (C 120 255 200 0), (C 120 255 200 0), 0
$blend = New-Object System.Drawing.Drawing2D.ColorBlend 3
$blend.Colors = @((C 120 255 200 0), (C 160 255 215 150), (C 120 255 200 0)); $blend.Positions = @([float]0, [float]0.5, [float]1)
$lb.InterpolationColors = $blend
$g.FillRectangle($lb, 0, $floorY, $W, 3)
$f = Font 150; $sf = New-Object System.Drawing.StringFormat; $sf.Alignment = 'Center'; $sf.LineAlignment = 'Center'
$st = $g.Save(); $g.TranslateTransform($W / 2, 975); $g.ScaleTransform(1.6, 0.42)
$g.DrawString('CREADORES', $f, (New-Object System.Drawing.SolidBrush (C 170 255 220 34)), 0, 0, $sf)
$g.Restore($st)
# viñeta
$p = New-Object System.Drawing.Drawing2D.GraphicsPath; $p.AddEllipse(-500, -420, ($W + 1000), ($H + 840))
$pg = New-Object System.Drawing.Drawing2D.PathGradientBrush $p; $pg.CenterColor = (C 0 0 0 0); $pg.SurroundColors = @((C 0 0 0 200))
$blend = New-Object System.Drawing.Drawing2D.ColorBlend 3
$blend.Colors = @((C 0 0 0 200), (C 0 0 0 40), (C 0 0 0 0)); $blend.Positions = @([float]0, [float]0.35, [float]1)
$pg.InterpolationColors = $blend
$g.FillRectangle($pg, 0, 0, $W, $H)
Save $c[0] $g 'backgrounds\arena.jpg' $true

# ---------- vidrio: paneles, el panel de página y el borde ----------
VGrad 'ui\panel.png' 256 (C 44 96 82 150) (C 6 26 22 195)
VGrad 'backgrounds\black.png' 256 (C 30 70 60 205) (C 5 20 17 225)
$c = New-Canvas 4 4; $c[1].Clear((C 255 255 255 60)); Save $c[0] $c[1] 'ui\line.png'
$c = New-Canvas 4 4; $c[1].Clear((C 255 255 255 120)); Save $c[0] $c[1] 'ui\line_hi.png'
# barra de título (arriba) y de ayudas (abajo)
VGrad 'ui\header.png' 128 (C 0 10 8 215) (C 0 18 15 150)
VGrad 'ui\footer.png' 64 (C 0 12 10 120) (C 0 8 6 215)

# ---------- teclas de la barra de ayudas: las de teclado (key_*.png) y las del mando (key_*_pad.png, solo el botón de
# color); UiStyle::Hints usa las del mando cuando hay uno conectado ----------
function Key($rel, $label, $pad, $padColor, $arrows) {
  $kw = 200; $kh = 64
  $c = New-Canvas $kw $kh; $g = $c[1]
  $r = RoundRect 2 2 ($kw - 4) ($kh - 4) 14
  $g.FillPath((New-Object System.Drawing.SolidBrush (C 255 255 255 34)), $r)
  $g.DrawPath((New-Object System.Drawing.Pen (C 255 255 255 150), 3), $r)
  $white = New-Object System.Drawing.SolidBrush (C 245 248 246)
  $sf = New-Object System.Drawing.StringFormat; $sf.Alignment = 'Center'; $sf.LineAlignment = 'Center'
  if ($arrows) {
    $mid = $kh / 2
    foreach ($tri in $arrows) { $g.FillPolygon($white, [System.Drawing.PointF[]]($tri | ForEach-Object { New-Object System.Drawing.PointF ([float]$_[0]), ([float]($_[1] + $mid)) })) }
  } else {
    $g.DrawString($label, (Font 30), $white, (New-Object System.Drawing.RectangleF 0, 2, $kw, $kh), $sf)
  }
  Save $c[0] $g $rel
}
Key 'ui\key_enter.png' 'ENTER' '' $null $null
Key 'ui\key_esc.png' 'ESC' '' $null $null
function PadKey($rel, $pad, $padColor) {
  $c = New-Canvas 64 64; $g = $c[1]
  $g.FillEllipse((New-Object System.Drawing.SolidBrush $padColor), 4, 4, 56, 56)
  $g.DrawEllipse((New-Object System.Drawing.Pen (C 255 255 255 150), 3), 4, 4, 56, 56)
  $sf = New-Object System.Drawing.StringFormat; $sf.Alignment = 'Center'; $sf.LineAlignment = 'Center'
  $g.DrawString($pad, (Font 32), (New-Object System.Drawing.SolidBrush (C 245 248 246)), (New-Object System.Drawing.RectangleF 0, 3, 64, 64), $sf)
  Save $c[0] $g $rel
}
PadKey 'ui\key_enter_pad.png' 'A' (C 60 170 70)
PadKey 'ui\key_esc_pad.png' 'B' (C 200 55 50)
Key 'ui\key_lr.png' '' '' $null @(@(@(46, 0), @(78, -18), @(78, 18)), @(@(154, 0), @(122, -18), @(122, 18)))
Key 'ui\key_dir.png' '' '' $null @(@(@(100, -22), @(90, -10), @(110, -10)), @(@(100, 22), @(90, 10), @(110, 10)), @(@(78, 0), @(90, -10), @(90, 10)), @(@(122, 0), @(110, -10), @(110, 10)))
Key 'ui\key_ud.png' '' '' $null @(@(@(70, -16), @(52, 14), @(88, 14)), @(@(130, 16), @(112, -14), @(148, -14)))

# ---------- la misma paleta verde en las texturas viejas (eran azul marino): tarjetas del inicio, recuadros, sombras ----------
VGrad 'ui\tile.png' 128 (C 40 88 76 232) (C 8 32 27 242)
VGrad 'ui\tile_on.png' 128 (C 70 150 126 245) (C 18 64 52 248)
# el resto: mismo alfa, el color pasa al verde oscuro del fondo
function Recolor($rel, $r, $g, $b) {
  $path = Join-Path $dst $rel
  $src = [System.Drawing.Bitmap]::FromFile($path); $bmp = New-Object System.Drawing.Bitmap $src; $src.Dispose()
  for ($y = 0; $y -lt $bmp.Height; $y++) { for ($x = 0; $x -lt $bmp.Width; $x++) { $bmp.SetPixel($x, $y, (C $r $g $b $bmp.GetPixel($x, $y).A)) } }
  $bmp.Save($path, [System.Drawing.Imaging.ImageFormat]::Png); $bmp.Dispose()
  Write-Output "ok $rel"
}
foreach ($rel in @('ui\shade_top.png', 'ui\shade_bottom.png', 'ui\inset.png', 'ui\dim.png')) { Recolor $rel 3 14 11 }
Recolor 'ui\grey.png' 56 76 70

# ---------- LOCAL / VISITA en vertical, a los costados ----------
foreach ($side in @(@('ui\lado_local.png', 'LOCAL', -90), @('ui\lado_visita.png', 'VISITA', 90))) {
  $c = New-Canvas 220 1000; $g = $c[1]
  $st = $g.Save(); $g.TranslateTransform(110, 500); $g.RotateTransform($side[2])
  $sf = New-Object System.Drawing.StringFormat; $sf.Alignment = 'Center'; $sf.LineAlignment = 'Center'
  $path = New-Object System.Drawing.Drawing2D.GraphicsPath; $path.FillMode = [System.Drawing.Drawing2D.FillMode]::Winding # la fuente tiene contornos superpuestos
  $path.AddString($side[1], (New-Object System.Drawing.FontFamily 'Bahnschrift'), [int][System.Drawing.FontStyle]::Bold, 190, (New-Object System.Drawing.PointF 0, 0), $sf)
  $g.FillPath((New-Object System.Drawing.SolidBrush (C 235 255 245 205)), $path)
  $g.Restore($st)
  Save $c[0] $g $side[0]
}

# ---------- estrellas de valoración ----------
function Star($rel, $fill, $half) {
  $c = New-Canvas 64 64; $g = $c[1]
  $pts = for ($i = 0; $i -lt 10; $i++) { $a = [math]::PI / 5 * $i - [math]::PI / 2; $rr = if ($i % 2) { 12 } else { 29 }; New-Object System.Drawing.PointF ([float](32 + $rr * [math]::Cos($a))), ([float](34 + $rr * [math]::Sin($a))) }
  $g.FillPolygon((New-Object System.Drawing.SolidBrush (C 255 255 255 45)), [System.Drawing.PointF[]]$pts)
  if ($fill) {
    if ($half) { $g.SetClip((New-Object System.Drawing.Rectangle 0, 0, 32, 64)) }
    $g.FillPolygon((New-Object System.Drawing.SolidBrush (C 232 190 72)), [System.Drawing.PointF[]]$pts)
    $g.ResetClip()
  }
  Save $c[0] $g $rel
}
Star 'ui\star_on.png' $true $false
Star 'ui\star_half.png' $true $true
Star 'ui\star_off.png' $false $false

# ---------- silueta de camiseta: alfa encima del frente del atlas de la camiseta (x 0-512, y 0-580 de 1024) ----------
$c = New-Canvas 256 290; $g = $c[1]
$path = New-Object System.Drawing.Drawing2D.GraphicsPath
$path.AddLines([System.Drawing.PointF[]]@(
  (New-Object System.Drawing.PointF 92, 2), (New-Object System.Drawing.PointF 4, 34), (New-Object System.Drawing.PointF 0, 46),
  (New-Object System.Drawing.PointF 18, 104), (New-Object System.Drawing.PointF 56, 92), (New-Object System.Drawing.PointF 58, 286),
  (New-Object System.Drawing.PointF 198, 286), (New-Object System.Drawing.PointF 200, 92), (New-Object System.Drawing.PointF 238, 104),
  (New-Object System.Drawing.PointF 256, 46), (New-Object System.Drawing.PointF 252, 34), (New-Object System.Drawing.PointF 164, 2)))
$path.AddBezier(164, 2, 150, 26, 106, 26, 92, 2)
$path.CloseFigure()
$g.FillPath((New-Object System.Drawing.SolidBrush (C 255 255 255)), $path)
Save $c[0] $g "ui\shirt_mask.png"

# ---------- marcador de la tanda: un punto por penal ----------
foreach ($dot in @(@('ui\pen_gol.png', (C 70 200 90)), @('ui\pen_errado.png', (C 215 60 55)), @('ui\pen_vacio.png', (C 255 255 255 70)))) {
  $c = New-Canvas 32 32; $g = $c[1]
  $g.FillEllipse((New-Object System.Drawing.SolidBrush $dot[1]), 3, 3, 26, 26)
  $g.DrawEllipse((New-Object System.Drawing.Pen (C 255 255 255 160), 2), 3, 3, 26, 26)
  Save $c[0] $g $dot[0]
}

foreach ($rel in @('backgrounds\arena.jpg', 'backgrounds\black.png')) { Copy-Item (Join-Path $dst $rel) (Join-Path $root "out\media\menu\$rel") -Force }
Copy-Item (Join-Path $dst 'ui\*') (Join-Path $root 'out\media\menu\ui') -Force
Write-Output 'copiado a out\media\menu'
