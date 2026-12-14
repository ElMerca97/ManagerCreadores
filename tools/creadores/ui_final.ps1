# Imágenes de los menús y del marcador de GF con el estilo de ManagerCreadores_Final (scripts/ui/UITheme.gd).
# Escribe en data/media/menu y copia a out/media/menu. Uso: powershell -NoProfile -ExecutionPolicy Bypass -File ui_final.ps1
Add-Type -AssemblyName System.Drawing
$ErrorActionPreference = 'Stop'
$root = Split-Path (Split-Path $PSScriptRoot)
$dst = Join-Path $root 'data\media\menu'

function C($r, $g, $b, $a = 255) { [System.Drawing.Color]::FromArgb($a, $r, $g, $b) }
$BG = C 10 11 15; $BG_ALT = C 16 18 25; $SURFACE = C 21 24 33; $SURFACE_HI = C 29 33 44; $SURFACE_TOP = C 38 43 56
$BORDER = C 42 47 60; $GOLD = C 212 167 58; $GOLD_LIGHT = C 240 205 114; $GOLD_DARK = C 125 95 28
$TEXT = C 244 245 247; $MUTED = C 154 161 174; $DANGER = C 224 82 79

function New-Canvas($w, $h) {
  $bmp = New-Object System.Drawing.Bitmap $w, $h, ([System.Drawing.Imaging.PixelFormat]::Format32bppArgb)
  $g = [System.Drawing.Graphics]::FromImage($bmp)
  $g.SmoothingMode = 'AntiAlias'; $g.TextRenderingHint = 'AntiAliasGridFit'; $g.InterpolationMode = 'HighQualityBicubic'
  $g.Clear([System.Drawing.Color]::Transparent)
  return @($bmp, $g)
}
function Save($bmp, $g, $rel) {
  $g.Dispose(); $path = Join-Path $dst $rel
  $bmp.Save($path, [System.Drawing.Imaging.ImageFormat]::Png); $bmp.Dispose()
  Write-Output "ok $rel"
}
function RoundRect($x, $y, $w, $h, $r) {
  $p = New-Object System.Drawing.Drawing2D.GraphicsPath
  $d = $r * 2
  $p.AddArc($x, $y, $d, $d, 180, 90); $p.AddArc($x + $w - $d, $y, $d, $d, 270, 90)
  $p.AddArc($x + $w - $d, $y + $h - $d, $d, $d, 0, 90); $p.AddArc($x, $y + $h - $d, $d, $d, 90, 90)
  $p.CloseFigure(); return $p
}
function Font($size, $style = 'Bold') {
  try { return New-Object System.Drawing.Font('Bahnschrift', [float]$size, [System.Drawing.FontStyle]$style, [System.Drawing.GraphicsUnit]::Pixel) }
  catch { return New-Object System.Drawing.Font('Segoe UI', [float]$size, [System.Drawing.FontStyle]$style, [System.Drawing.GraphicsUnit]::Pixel) }
}
function Text($g, $s, $size, $color, $cx, $cy, $style = 'Bold') {
  $f = Font $size $style
  $sf = New-Object System.Drawing.StringFormat; $sf.Alignment = 'Center'; $sf.LineAlignment = 'Center'
  $g.DrawString($s, $f, (New-Object System.Drawing.SolidBrush $color), [float]$cx, [float]$cy, $sf)
  $f.Dispose()
}
# Escudo de Final (assets/ui/logo.svg, viewBox 100x116) con centro (cx, cy) y alto h.
function Logo($g, $cx, $cy, $h) {
  $s = $h / 116.0; $ox = $cx - 50 * $s; $oy = $cy - 58 * $s
  function P($x, $y) { New-Object System.Drawing.PointF ([float]($ox + $x * $s)), ([float]($oy + $y * $s)) }
  $shield = New-Object System.Drawing.Drawing2D.GraphicsPath
  $shield.AddLine((P 50 3), (P 96 15)); $shield.AddLine((P 96 15), (P 96 56))
  $shield.AddBezier((P 96 56), (P 96 84), (P 76 102), (P 50 113)); $shield.AddBezier((P 50 113), (P 24 102), (P 4 84), (P 4 56))
  $shield.AddLine((P 4 56), (P 4 15)); $shield.CloseFigure()
  $g.FillPath((New-Object System.Drawing.SolidBrush (C 15 16 22)), $shield)
  $g.DrawPath((New-Object System.Drawing.Pen $GOLD, ([float](4 * $s))), $shield)
  $inner = New-Object System.Drawing.Drawing2D.GraphicsPath
  $inner.AddLine((P 50 10), (P 89 20)); $inner.AddLine((P 89 20), (P 89 56))
  $inner.AddBezier((P 89 56), (P 89 80), (P 72 95), (P 50 105)); $inner.AddBezier((P 50 105), (P 28 95), (P 11 80), (P 11 56))
  $inner.AddLine((P 11 56), (P 11 20)); $inner.CloseFigure()
  $g.DrawPath((New-Object System.Drawing.Pen (C 240 205 114 128), ([float](1.2 * $s))), $inner)
  $star = @((P 50 20), (P 54.7 32.5), (P 68 33), (P 57.6 41.3), (P 61.2 54), (P 50 46.6), (P 38.8 54), (P 42.4 41.3), (P 32 33), (P 45.3 32.5))
  $g.FillPolygon((New-Object System.Drawing.SolidBrush $GOLD_LIGHT), [System.Drawing.PointF[]]$star)
  $pen = New-Object System.Drawing.Pen $GOLD, ([float](6 * $s)); $pen.LineJoin = 'Round'
  $g.DrawLines($pen, [System.Drawing.PointF[]]@((P 26 66), (P 50 80), (P 74 66)))
  $pen2 = New-Object System.Drawing.Pen (C 212 167 58 178), ([float](4.5 * $s)); $pen2.LineJoin = 'Round'
  $g.DrawLines($pen2, [System.Drawing.PointF[]]@((P 30 82), (P 50 94), (P 70 82)))
}
function Backdrop($g, $w, $h) {
  $rect = New-Object System.Drawing.Rectangle -2, -2, ($w + 4), ($h + 4)
  $g.FillRectangle((New-Object System.Drawing.Drawing2D.LinearGradientBrush $rect, $BG_ALT, $BG, 90.0), $rect)
  $glow = New-Object System.Drawing.Drawing2D.GraphicsPath; $glow.AddEllipse([int](-$w * 0.2), [int](-$h * 0.45), [int]($w * 1.4), [int]($h * 0.9))
  $pg = New-Object System.Drawing.Drawing2D.PathGradientBrush $glow
  $pg.CenterColor = C 212 167 58 34; $pg.SurroundColors = @([System.Drawing.Color]::FromArgb(0, 10, 11, 15))
  $g.FillPath($pg, $glow)
}
function GoldRule($g, $cx, $y, $half) {
  $b = New-Object System.Drawing.Drawing2D.LinearGradientBrush (New-Object System.Drawing.RectangleF ([float]($cx - $half)), ([float]$y), ([float]($half * 2)), 3.0), (C 212 167 58 0), $GOLD, 0.0
  $blend = New-Object System.Drawing.Drawing2D.ColorBlend 3
  $blend.Colors = @((C 212 167 58 0), $GOLD, (C 212 167 58 0)); $blend.Positions = @(0.0, 0.5, 1.0); $b.InterpolationColors = $blend
  $g.FillRectangle($b, [float]($cx - $half), [float]$y, [float]($half * 2), 3.0)
}

# fondo de los paneles de menú (pausa, opciones...): el BG de Final, translúcido sobre el partido
$c = New-Canvas 16 16; $c[1].Clear((C 10 11 15 205)); Save $c[0] $c[1] 'backgrounds\black.png'

# portada y despedida
foreach ($pair in @(@('backgrounds\intro01.png', 'Motor de partido 3D', 'Pulsa cualquier tecla'), @('backgrounds\outro01.png', '¡Gracias por jugar!', ''))) {
  $c = New-Canvas 1280 1024; $g = $c[1]; Backdrop $g 1280 1024
  Logo $g 640 330 300
  Text $g 'MANAGER CREADORES' 92 $GOLD_LIGHT 640 590
  GoldRule $g 640 655 330
  Text $g $pair[1] 40 $TEXT 640 715 'Regular'
  if ($pair[2]) { Text $g $pair[2] 28 $MUTED 640 900 'Regular' }
  Save $c[0] $g $pair[0]
}

# título del menú principal (transparente)
$c = New-Canvas 512 180; $g = $c[1]
Text $g 'MANAGER' 70 $TEXT 256 52; Text $g 'CREADORES' 70 $GOLD_LIGHT 256 128
Save $c[0] $g 'main\title01.png'

# pantalla de carga: los nombres y escudos los pone el juego (35 % y 48-60 % de alto)
$c = New-Canvas 1280 1024; $g = $c[1]; Backdrop $g 1280 1024
Logo $g 640 130 150
Text $g 'CARGANDO PARTIDO' 40 $GOLD 640 250
GoldRule $g 640 290 300
Text $g 'VS' 96 $GOLD_LIGHT 640 560
$panel = RoundRect 100 790 1080 170 18
$g.FillPath((New-Object System.Drawing.SolidBrush $SURFACE), $panel); $g.DrawPath((New-Object System.Drawing.Pen $BORDER, 2.0), $panel)
Text $g 'CÁMARA:  F1 Retransmisión · F2 Táctica · F3 Fondo · F4 Seguimiento · F5 Libre · F6 Realizador' 23 $TEXT 640 828 'Regular'
Text $g '+ / -  o rueda: zoom   ·   Retroceso: restablecer   ·   C: siguiente (desde el banco)' 23 $MUTED 640 870 'Regular'
Text $g 'VELOCIDAD:  1  x1 · 2  x2 · 3  x4 · 4  x6 · 5  x16     ·     ESC: tácticas y cambios' 23 $GOLD_LIGHT 640 915 'Regular'
Save $c[0] $g 'main\loading01.png'

# marcador: panel oscuro con borde dorado y caja central para el resultado
$c = New-Canvas 900 100; $g = $c[1]
$p = RoundRect 1 1 897 97 22
$g.FillPath((New-Object System.Drawing.SolidBrush (C 21 24 33 238)), $p)
$mid = RoundRect 368 8 164 84 14
$g.FillPath((New-Object System.Drawing.SolidBrush $SURFACE_TOP), $mid)
$g.DrawPath((New-Object System.Drawing.Pen $GOLD_DARK, 2.0), $p)
Save $c[0] $g 'scoreboard_bg.png'

# radar: cancha oscura translúcida con líneas grises y borde dorado
$c = New-Canvas 550 360; $g = $c[1]
$p = RoundRect 1 1 547 357 16
$g.FillPath((New-Object System.Drawing.SolidBrush (C 10 11 15 175)), $p)
$g.DrawPath((New-Object System.Drawing.Pen $GOLD_DARK, 2.0), $p)
$line = New-Object System.Drawing.Pen (C 154 161 174 120), 2.0
$m = 8; $W = 550 - 2 * $m; $H = 360 - 2 * $m
$g.DrawRectangle($line, $m, $m, $W, $H)
$g.DrawLine($line, 275, $m, 275, 360 - $m)
$r = $W * 9.15 / 105; $g.DrawEllipse($line, [float](275 - $r), [float](180 - $r), [float](2 * $r), [float](2 * $r))
foreach ($side in 0, 1) {
  $bw = $W * 16.5 / 105; $bh = $H * 40.3 / 68; $gw = $W * 5.5 / 105; $gh = $H * 18.3 / 68
  $bx = if ($side) { 550 - $m - $bw } else { $m }; $gx = if ($side) { 550 - $m - $gw } else { $m }
  $g.DrawRectangle($line, [float]$bx, [float](180 - $bh / 2), [float]$bw, [float]$bh)
  $g.DrawRectangle($line, [float]$gx, [float](180 - $gh / 2), [float]$gw, [float]$gh)
}
Save $c[0] $g 'radar\radar.png'

# fichas del radar: local dorado, visitante rojo, balón blanco
foreach ($dot in @(@('radar\p1.png', 16, $GOLD), @('radar\p2.png', 16, $DANGER), @('radar\ball.png', 8, $TEXT))) {
  $n = $dot[1]; $c = New-Canvas $n $n; $g = $c[1]
  $g.FillEllipse((New-Object System.Drawing.SolidBrush $BG), 0, 0, $n - 1, $n - 1)
  $g.FillEllipse((New-Object System.Drawing.SolidBrush $dot[2]), 1.5, 1.5, $n - 4, $n - 4)
  Save $c[0] $g $dot[0]
}

# cartas de jugador (PlayerCard.gd + RaritySystem.gd de Final), a 2x de 240x340; los textos los pone el juego
function Hex($h, $a = 255) { C ([Convert]::ToInt32($h.Substring(0, 2), 16)) ([Convert]::ToInt32($h.Substring(2, 2), 16)) ([Convert]::ToInt32($h.Substring(4, 2), 16)) $a }
New-Item -ItemType Directory -Force (Join-Path $dst 'cards') | Out-Null
foreach ($t in @(@('legend', '4a3407', '0d0902', 'ffe28a', 'fff3c4', 4), @('elite', '24172f', '08050b', 'f0cd72', 'c99bff', 3), @('special', '13203a', '05070d', '5aa9ff', '9fd3ff', 2),
                 @('gold', '3a2f12', '100c04', 'd4a73a', 'f0cd72', 1), @('silver', '2c3139', '0d0f12', 'aeb6c2', 'dfe5ee', 0), @('bronze', '38251a', '120c08', 'b0764a', 'd9965f', 0))) {
  $c = New-Canvas 480 680; $g = $c[1]; $g.ScaleTransform(2, 2)
  $card = RoundRect 1.5 1.5 237 337 18
  $g.FillPath((New-Object System.Drawing.Drawing2D.LinearGradientBrush (New-Object System.Drawing.RectangleF 0, 0, 240, 340), (Hex $t[1]), (Hex $t[2]), 90.0), $card)
  $g.SetClip($card)
  for ($i = 0; $i -lt $t[5]; $i++) {
    $x0 = 96 + $i * 44
    $g.FillPolygon((New-Object System.Drawing.SolidBrush (Hex $t[4] 14)), [System.Drawing.PointF[]]@((New-Object System.Drawing.PointF $x0, 0), (New-Object System.Drawing.PointF ($x0 + 20), 0), (New-Object System.Drawing.PointF ($x0 - 112), 340), (New-Object System.Drawing.PointF ($x0 - 132), 340)))
  }
  # silueta del retrato (Final dibuja la cara; aquí una figura neutra)
  $sil = New-Object System.Drawing.SolidBrush (Hex $t[4] 60)
  $g.FillEllipse($sil, 133, 34, 52, 60)
  $body = New-Object System.Drawing.Drawing2D.GraphicsPath; $body.AddBezier(104, 174, 108, 118, 210, 118, 214, 174); $body.CloseFigure()
  $g.FillPath($sil, $body)
  $g.FillRectangle((New-Object System.Drawing.SolidBrush (C 0 0 0 46)), 92, 150, 134, 24)
  $g.ResetClip()
  $g.DrawLine((New-Object System.Drawing.Pen (Hex $t[3] 166), 1.0), 24, 214, 216, 214)
  $g.DrawLine((New-Object System.Drawing.Pen (Hex $t[3] 77), 1.0), 120, 226, 120, 302)
  $g.DrawLine((New-Object System.Drawing.Pen (Hex $t[3] 64), 1.0), 60, 309, 180, 309)
  $g.DrawPath((New-Object System.Drawing.Pen (Hex $t[3]), 2.5), $card)
  $g.DrawPath((New-Object System.Drawing.Pen (C 212 167 58 82), 1.0), (RoundRect 8.5 8.5 223 323 12))
  Save $c[0] $g "cards\card_$($t[0]).png"
}

# menú principal al estilo de Final: escudo + MANAGER / CREADORES + lema (transparente)
$c = New-Canvas 900 220; $g = $c[1]
Logo $g 85 110 190
$l = New-Object System.Drawing.StringFormat; $l.Alignment = 'Near'; $l.LineAlignment = 'Center'
$g.DrawString('MANAGER', (Font 36), (New-Object System.Drawing.SolidBrush $MUTED), 190.0, 34.0, $l)
$g.DrawString('CREADORES', (Font 96), (New-Object System.Drawing.SolidBrush $GOLD_LIGHT), 182.0, 112.0, $l)
$g.DrawString('Gestión de fútbol 8  ·  Modo Entrenador', (Font 28 'Regular'), (New-Object System.Drawing.SolidBrush $MUTED), 192.0, 190.0, $l)
Save $c[0] $g 'main\title02.png'

# cancha vertical de la alineación (arco propio abajo); proporción del hueco en pantalla: 58% x 92% de 5:4
$W = 788; $H = 1000
$c = New-Canvas $W $H; $g = $c[1]
$g.FillPath((New-Object System.Drawing.SolidBrush (C 28 92 48)), (RoundRect 0 0 $W $H 18))
$stripe = New-Object System.Drawing.SolidBrush (C 33 104 55)
for ($i = 0; $i -lt 10; $i += 2) { $g.FillRectangle($stripe, 24, 24 + $i * ($H - 48) / 10, $W - 48, ($H - 48) / 10) }
$pen = New-Object System.Drawing.Pen (C 230 240 232 200), 4
$m = 24; $pw = $W - 2 * $m; $ph = $H - 2 * $m
$g.DrawRectangle($pen, $m, $m, $pw, $ph)
$g.DrawLine($pen, $m, $H / 2, $W - $m, $H / 2)
$g.DrawEllipse($pen, $W / 2 - 80, $H / 2 - 80, 160, 160)
$g.FillEllipse((New-Object System.Drawing.SolidBrush (C 230 240 232 200)), $W / 2 - 6, $H / 2 - 6, 12, 12)
foreach ($top in @($true, $false)) {
  $bw = $pw * 0.55; $bh = $ph * 0.16; $sw = $pw * 0.26; $sh = $ph * 0.06
  $y = if ($top) { $m } else { $H - $m - $bh }; $g.DrawRectangle($pen, ($W - $bw) / 2, $y, $bw, $bh)
  $y = if ($top) { $m } else { $H - $m - $sh }; $g.DrawRectangle($pen, ($W - $sw) / 2, $y, $sw, $sh)
  $gw = $pw * 0.16; $y = if ($top) { $m - 14 } else { $H - $m }; $g.DrawRectangle($pen, ($W - $gw) / 2, $y, $gw, 14)
}
Save $c[0] $g 'cards\pitch.png'

Copy-Item (Join-Path $dst '*') (Join-Path $root 'out\media\menu') -Recurse -Force
Write-Output 'copiado a out\media\menu'
