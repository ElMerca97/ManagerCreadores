# Genera las camisetas (kit_01 local, kit_02 visitante) de cada club a partir de kits.txt.
# Usa la silueta (canal alfa) de una camiseta original del juego como máscara del atlas UV de 1024 px:
# camiseta arriba (y < 420), pantalón (420-580), medias (580-770).
param(
  [string]$Root = (Resolve-Path "$PSScriptRoot\..\..").Path,
  [string]$KitsFile = (Join-Path $PSScriptRoot "kits.txt"), # tools/reales/imagenes.ps1 pasa la suya
  [string]$OutSub = "creadores"
)
$ErrorActionPreference = "Stop"
Add-Type -AssemblyName System.Drawing
Add-Type -ReferencedAssemblies System.Drawing -TypeDefinition @"
using System;
using System.Drawing;
using System.Drawing.Imaging;
using System.Runtime.InteropServices;
public static class KitMaker {
  public static void Make(string mask, string outPath, Color shirt, Color shorts, Color socks, Color trim) {
    using (var src = new Bitmap(mask))
    using (var dst = new Bitmap(src.Width, src.Height, PixelFormat.Format32bppArgb)) {
      var r = new Rectangle(0, 0, src.Width, src.Height);
      var sd = src.LockBits(r, ImageLockMode.ReadOnly, PixelFormat.Format32bppArgb);
      var dd = dst.LockBits(r, ImageLockMode.WriteOnly, PixelFormat.Format32bppArgb);
      int n = sd.Stride * src.Height;
      byte[] a = new byte[n]; byte[] b = new byte[n];
      Marshal.Copy(sd.Scan0, a, 0, n);
      float k = src.Height / 1024f;
      for (int y = 0; y < src.Height; y++) {
        float yy = y / k;
        for (int x = 0; x < src.Width; x++) {
          int i = y * sd.Stride + x * 4;
          float xx = x / k;
          Color c = yy < 420 ? shirt : yy < 580 ? shorts : socks;
          // cuello y puños con el color de detalle
          bool collar = yy < 40 && ((xx > 200 && xx < 310) || (xx > 710 && xx < 820));
          bool cuff = yy < 160 && yy > 135 && (xx < 108 || (xx > 404 && xx < 620) || xx > 916);
          bool sockTop = yy >= 585 && yy < 620;
          if (collar || cuff || sockTop) c = trim;
          b[i] = c.B; b[i + 1] = c.G; b[i + 2] = c.R; b[i + 3] = a[i + 3];
        }
      }
      Marshal.Copy(b, 0, dd.Scan0, n);
      src.UnlockBits(sd); dst.UnlockBits(dd);
      dst.Save(outPath, ImageFormat.Png);
    }
  }
}
"@

$img = Join-Path $Root "data\databases\default\images_teams"
$mask = Join-Path $img "eredivisie\afcajax_kit_01.png"
$out = Join-Path $img $OutSub
New-Item -ItemType Directory -Force $out | Out-Null
foreach ($line in Get-Content $KitsFile) {
  if (-not $line.Trim()) { continue }
  $id, $c1, $c2, $c3 = $line.Split("|")
  $p = [System.Drawing.ColorTranslator]::FromHtml($c1)
  $s = [System.Drawing.ColorTranslator]::FromHtml($c2)
  $t = [System.Drawing.ColorTranslator]::FromHtml($c3)
  $dir = Join-Path $out $id; New-Item -ItemType Directory -Force $dir | Out-Null
  [KitMaker]::Make($mask, (Join-Path $dir "${id}_kit_01.png"), $p, $s, $p, $t)
  [KitMaker]::Make($mask, (Join-Path $dir "${id}_kit_02.png"), $s, $p, $s, $t)
  Write-Output "camisetas $id"
}

# cuello y puños de las lisas en su lugar del modelo, y las hechas a partir de fotos (pisan a las generadas arriba)
if ($OutSub -ne "creadores") { return }
node (Join-Path $PSScriptRoot "kits_lisas.js")
node (Join-Path $PSScriptRoot "kit_disenos.js")
