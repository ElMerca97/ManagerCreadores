# Arma setup.exe con el juego adentro.
# Uso: powershell -File hacer_setup.ps1 <carpeta del juego armado (la de ManagerCreadores.exe)> <setup.exe de salida>
param([Parameter(Mandatory)] [string] $Juego, [Parameter(Mandatory)] [string] $Salida)
$ErrorActionPreference = 'Stop'
Add-Type -AssemblyName System.IO.Compression.FileSystem
$aqui = $PSScriptRoot
$zip = Join-Path $env:TEMP 'juego_setup.zip'
if (Test-Path $zip) { Remove-Item $zip }
[IO.Compression.ZipFile]::CreateFromDirectory($Juego, $zip, [IO.Compression.CompressionLevel]::Optimal, $false)
$fw = "$env:WINDIR\Microsoft.NET\Framework\v4.0.30319"
& "$fw\csc.exe" /nologo /target:winexe /optimize+ /out:"$Salida" /win32icon:"$aqui\setup.ico" `
  /resource:"$zip",juego.zip /resource:"$aqui\logo.png",logo.png `
  /r:System.IO.Compression.dll /r:System.IO.Compression.FileSystem.dll /r:System.Windows.Forms.dll /r:System.Drawing.dll `
  "$aqui\setup.cs"
$ok = $LASTEXITCODE
Remove-Item $zip
if ($ok -ne 0) { throw "csc fallo ($ok)" }
'{0}  {1:N0} MB' -f $Salida, ((Get-Item $Salida).Length / 1MB)
