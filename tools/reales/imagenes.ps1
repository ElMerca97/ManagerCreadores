# Camisetas, escudos y logo de la liga "Reales".
# Uso: powershell -File tools/reales/imagenes.ps1   (escribe en data/ y copia a out/)
$ErrorActionPreference = "Stop"
$Root = (Resolve-Path "$PSScriptRoot\..\..").Path
Add-Type -AssemblyName System.Drawing
$clubs = Get-Content (Join-Path $PSScriptRoot "reales.json") -Raw -Encoding UTF8 | ConvertFrom-Json

function Shade($c, $k) { [System.Drawing.Color]::FromArgb([int]($c.R * $k), [int]($c.G * $k), [int]($c.B * $k)) }

# camisetas: kit_01 con color1, kit_02 con color2 (make_kits.ps1)
$kits = Join-Path $env:TEMP "kits_reales.txt"
$lines = foreach ($c in $clubs) { $s = $c.short.ToLower(); "$s|$($c.c1)|$($c.c2)|$($c.c2)" }
Set-Content -Path $kits -Value $lines -Encoding ASCII
& (Join-Path $Root "tools\creadores\make_kits.ps1") -KitsFile $kits -OutSub "reales"

# escudos: el oficial si está en tools/reales/escudos/<sigla>.png (de Wikipedia, 512 px; no van a git);
# si no, un círculo con el color del club, aro del segundo color y la sigla
$img = Join-Path $Root "data\databases\default\images_teams\reales"
foreach ($c in $clubs) {
  $s = $c.short.ToLower()
  $logo = Join-Path $img "$s\$($s)_logo.png"
  $real = Join-Path $PSScriptRoot "escudos\$s.png"
  if (Test-Path $real) { Copy-Item -Force $real $logo; Write-Output "escudo $s (oficial)"; continue }
  $c1 = [System.Drawing.ColorTranslator]::FromHtml($c.c1)
  $c2 = [System.Drawing.ColorTranslator]::FromHtml($c.c2)
  $bmp = New-Object System.Drawing.Bitmap 512, 512
  $g = [System.Drawing.Graphics]::FromImage($bmp)
  $g.SmoothingMode = "AntiAlias"; $g.TextRenderingHint = "AntiAliasGridFit"
  $g.FillEllipse((New-Object System.Drawing.SolidBrush $c2), 16, 16, 480, 480)
  $g.FillEllipse((New-Object System.Drawing.SolidBrush $c1), 48, 48, 416, 416)
  $g.DrawEllipse((New-Object System.Drawing.Pen (Shade $c1 0.6), 6), 48, 48, 416, 416)
  $lum = 0.299 * $c1.R + 0.587 * $c1.G + 0.114 * $c1.B
  $ink = if ($lum -gt 150) { Shade $c2 1.0 } else { [System.Drawing.Color]::White }
  if ($lum -gt 150 -and (0.299 * $c2.R + 0.587 * $c2.G + 0.114 * $c2.B) -gt 150) { $ink = [System.Drawing.Color]::FromArgb(30, 30, 40) }
  $font = New-Object System.Drawing.Font "Arial Black", 118, ([System.Drawing.FontStyle]::Bold), ([System.Drawing.GraphicsUnit]::Pixel)
  $fmt = New-Object System.Drawing.StringFormat; $fmt.Alignment = "Center"; $fmt.LineAlignment = "Center"
  $g.DrawString($c.short, $font, (New-Object System.Drawing.SolidBrush $ink), (New-Object System.Drawing.RectangleF 0, 0, 512, 520), $fmt)
  $g.Dispose()
  $bmp.Save($logo, [System.Drawing.Imaging.ImageFormat]::Png)
  $bmp.Dispose()
  Write-Output "escudo $s"
}

# logo de la liga
$bmp = New-Object System.Drawing.Bitmap 512, 512
$g = [System.Drawing.Graphics]::FromImage($bmp)
$g.SmoothingMode = "AntiAlias"; $g.TextRenderingHint = "AntiAliasGridFit"
$g.FillEllipse((New-Object System.Drawing.SolidBrush ([System.Drawing.Color]::FromArgb(212, 167, 58))), 16, 16, 480, 480)
$g.FillEllipse((New-Object System.Drawing.SolidBrush ([System.Drawing.Color]::FromArgb(20, 22, 30))), 40, 40, 432, 432)
$fmt = New-Object System.Drawing.StringFormat; $fmt.Alignment = "Center"; $fmt.LineAlignment = "Center"
$gold = New-Object System.Drawing.SolidBrush ([System.Drawing.Color]::FromArgb(240, 205, 114))
$g.DrawString("REALES", (New-Object System.Drawing.Font "Arial Black", 84, ([System.Drawing.FontStyle]::Bold), ([System.Drawing.GraphicsUnit]::Pixel)), $gold, (New-Object System.Drawing.RectangleF 0, 150, 512, 130), $fmt)
$g.DrawString("TOP 20 MUNDIAL", (New-Object System.Drawing.Font "Arial", 38, ([System.Drawing.FontStyle]::Bold), ([System.Drawing.GraphicsUnit]::Pixel)), $gold, (New-Object System.Drawing.RectangleF 0, 280, 512, 60), $fmt)
$g.Dispose()
$bmp.Save((Join-Path $Root "data\databases\default\images_competitions\reales.png"), [System.Drawing.Imaging.ImageFormat]::Png)
$bmp.Dispose()

# a out/ también
Copy-Item -Recurse -Force $img (Join-Path $Root "out\databases\default\images_teams\")
Copy-Item -Force (Join-Path $Root "data\databases\default\images_competitions\reales.png") (Join-Path $Root "out\databases\default\images_competitions\")
Write-Output "listo"
