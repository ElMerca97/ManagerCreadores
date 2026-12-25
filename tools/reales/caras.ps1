param([string]$Dir, [string]$Salida, [int]$Segundos = 55)
# busca dónde está la cara en cada foto (detector de Windows) para encuadrarla; no reconoce a nadie
Add-Type -AssemblyName System.Runtime.WindowsRuntime
$null = [Windows.Media.FaceAnalysis.FaceDetector, Windows.Media, ContentType = WindowsRuntime]
$null = [Windows.Storage.StorageFile, Windows.Storage, ContentType = WindowsRuntime]
$null = [Windows.Graphics.Imaging.BitmapDecoder, Windows.Graphics, ContentType = WindowsRuntime]
$null = [Windows.Graphics.Imaging.SoftwareBitmap, Windows.Graphics, ContentType = WindowsRuntime]
$asTask = ([System.WindowsRuntimeSystemExtensions].GetMethods() | Where-Object { $_.Name -eq 'AsTask' -and $_.GetParameters().Count -eq 1 -and $_.GetParameters()[0].ParameterType.Name -eq 'IAsyncOperation`1' })[0]
function Await($op, $type) { $t = $asTask.MakeGenericMethod($type).Invoke($null, @($op)); $t.Wait(20000) | Out-Null; $t.Result }
$det = Await ([Windows.Media.FaceAnalysis.FaceDetector]::CreateAsync()) ([Windows.Media.FaceAnalysis.FaceDetector])
$hechas = @{}; if (Test-Path $Salida) { Get-Content $Salida | ForEach-Object { $hechas[($_ -split "`t")[0]] = 1 } }
$reloj = [Diagnostics.Stopwatch]::StartNew(); $n = 0
foreach ($f in Get-ChildItem $Dir -Filter *.jpg) {
  if ($hechas[$f.BaseName]) { continue }
  if ($reloj.Elapsed.TotalSeconds -gt $Segundos) { "quedan"; break }
  try {
    $sf = Await ([Windows.Storage.StorageFile]::GetFileFromPathAsync($f.FullName)) ([Windows.Storage.StorageFile])
    $st = Await ($sf.OpenAsync([Windows.Storage.FileAccessMode]::Read)) ([Windows.Storage.Streams.IRandomAccessStream])
    $dec = Await ([Windows.Graphics.Imaging.BitmapDecoder]::CreateAsync($st)) ([Windows.Graphics.Imaging.BitmapDecoder])
    $bmp = Await ($dec.GetSoftwareBitmapAsync()) ([Windows.Graphics.Imaging.SoftwareBitmap])
    $gray = [Windows.Graphics.Imaging.SoftwareBitmap]::Convert($bmp, [Windows.Graphics.Imaging.BitmapPixelFormat]::Gray8)
    $faces = Await ($det.DetectFacesAsync($gray)) ([System.Collections.Generic.IList[Windows.Media.FaceAnalysis.DetectedFace]])
    $big = $faces | Sort-Object { -$_.FaceBox.Width } | Select-Object -First 1
    $line = if ($big) { "$($f.BaseName)`t$($gray.PixelWidth)`t$($gray.PixelHeight)`t$($big.FaceBox.X)`t$($big.FaceBox.Y)`t$($big.FaceBox.Width)`t$(@($faces).Count)" } else { "$($f.BaseName)`t0" }
    $st.Dispose()
  } catch { $line = "$($f.BaseName)`t0`terror $($_.Exception.Message)" }
  Add-Content -Path $Salida -Value $line -Encoding ASCII; $n++
}
"revisadas $n"
