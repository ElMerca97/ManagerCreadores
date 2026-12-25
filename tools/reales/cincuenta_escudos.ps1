# Escudos de los 50 equipos de cincuenta.json: clubes, dibujo propio (círculo con los colores y la sigla: los oficiales son
# marcas registradas); selecciones, su bandera en redondo. También el logo de la liga de selecciones.
# Uso: powershell -File tools/reales/cincuenta_escudos.ps1 -Banderas <carpeta con URU.png, ARG.png...>   (escribe en data/ y out/)
param([Parameter(Mandatory)][string]$Banderas)
$ErrorActionPreference = "Stop"
$Root = (Resolve-Path "$PSScriptRoot\..\..").Path
Add-Type -AssemblyName System.Drawing
$C = [System.Drawing.Color]
function Brush($c) { New-Object System.Drawing.SolidBrush $c }
function Badge($ring, [scriptblock]$fill) {
  $bmp = New-Object System.Drawing.Bitmap 512, 512
  $g = [System.Drawing.Graphics]::FromImage($bmp)
  $g.SmoothingMode = "AntiAlias"; $g.TextRenderingHint = "AntiAliasGridFit"; $g.InterpolationMode = "HighQualityBicubic"
  $g.FillEllipse((Brush $ring), 12, 12, 488, 488)
  & $fill $g
  $g.DrawEllipse((New-Object System.Drawing.Pen ($C::FromArgb(110, 0, 0, 0)), 5), 14, 14, 484, 484)
  $g.Dispose()
  $bmp
}
$center = New-Object System.Drawing.StringFormat; $center.Alignment = "Center"; $center.LineAlignment = "Center"
function Save($bmp, $rel) {
  foreach ($base in "data", "out") {
    $file = Join-Path $Root "$base\databases\default\$rel"
    New-Item -ItemType Directory -Force (Split-Path $file) | Out-Null
    $bmp.Save($file, [System.Drawing.Imaging.ImageFormat]::Png)
  }
  $bmp.Dispose()
}
$lum = { param($k) 0.299 * $k.R + 0.587 * $k.G + 0.114 * $k.B }
foreach ($t in (Get-Content (Join-Path $PSScriptRoot "cincuenta.json") -Raw -Encoding UTF8 | ConvertFrom-Json)) {
  $s = $t.short.ToLower()
  $c1 = [System.Drawing.ColorTranslator]::FromHtml($t.c1); $c2 = [System.Drawing.ColorTranslator]::FromHtml($t.c2)
  $flag = Join-Path $Banderas "$($t.short).png"
  if ($t.tipo -eq "seleccion" -and (Test-Path $flag)) {
    $img = [System.Drawing.Image]::FromFile($flag)
    $bmp = Badge ($C::FromArgb(212, 167, 58)) {
      param($g)
      $clip = New-Object System.Drawing.Drawing2D.GraphicsPath; $clip.AddEllipse(34, 34, 444, 444); $g.SetClip($clip)
      $w = [Math]::Max(444, 444 * $img.Width / $img.Height)
      $x = if ($t.short -in "URU", "USA", "CHI") { 34 } else { 256 - $w / 2 } # el sol, las estrellas: a la izquierda
      $g.DrawImage($img, [single]$x, [single]34, [single]$w, [single]444)
      $g.ResetClip()
    }
    $img.Dispose()
  } else {
    $bmp = Badge $c2 {
      param($g)
      $g.FillEllipse((Brush $c1), 44, 44, 424, 424)
      # banda con el segundo color y la sigla encima
      $clip = New-Object System.Drawing.Drawing2D.GraphicsPath; $clip.AddEllipse(44, 44, 424, 424); $g.SetClip($clip)
      $g.FillRectangle((Brush $c2), 44, 176, 424, 160); $g.ResetClip()
      $ink = if ((& $lum $c2) -gt 140) { if ((& $lum $c1) -lt 140) { $c1 } else { $C::FromArgb(25, 25, 35) } } else { $C::White }
      $font = New-Object System.Drawing.Font "Arial Black", 122, ([System.Drawing.FontStyle]::Bold), ([System.Drawing.GraphicsUnit]::Pixel)
      $g.DrawString($t.short, $font, (Brush $ink), (New-Object System.Drawing.RectangleF 0, 0, 512, 520), $center)
    }
  }
  if (-not (Test-Path "$PSScriptRoot\escudos\$s.png")) { Save $bmp "images_teams\reales\$s\$($s)_logo.png" } # con el oficial (escudos.js) no se pisa
}
$gold = $C::FromArgb(212, 167, 58)
$bmp = Badge $gold {
  param($g)
  $g.FillEllipse((Brush ($C::FromArgb(20, 22, 30))), 40, 40, 432, 432)
  $g.DrawString("SELEC-`nCIONES", (New-Object System.Drawing.Font "Arial Black", 74, ([System.Drawing.FontStyle]::Bold), ([System.Drawing.GraphicsUnit]::Pixel)), (Brush $gold), (New-Object System.Drawing.RectangleF 0, 0, 512, 520), $center)
}
Save $bmp "images_competitions\selecciones.png"
$bmp = Badge $gold {
  param($g)
  $g.FillEllipse((Brush ($C::FromArgb(20, 22, 30))), 40, 40, 432, 432)
  $g.DrawString("CLUBES`nDEL MUNDO", (New-Object System.Drawing.Font "Arial Black", 58, ([System.Drawing.FontStyle]::Bold), ([System.Drawing.GraphicsUnit]::Pixel)), (Brush $gold), (New-Object System.Drawing.RectangleF 0, 0, 512, 520), $center)
}
Save $bmp "images_competitions\reales.png"
