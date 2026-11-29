# Cuts atlas.png into the 24-bit BMPs that drawBmp() reads, written to ../../data.
Add-Type -AssemblyName System.Drawing
$out = Join-Path $PSScriptRoot "..\..\data"
$atlas = [System.Drawing.Bitmap]::FromFile((Join-Path $PSScriptRoot "atlas.png"))
foreach ($a in (Get-Content (Join-Path $PSScriptRoot "atlas.json") -Raw | ConvertFrom-Json)) {
  $rect = New-Object System.Drawing.Rectangle $a.x, $a.y, $a.w, $a.h
  $crop = $atlas.Clone($rect, [System.Drawing.Imaging.PixelFormat]::Format24bppRgb)
  $crop.Save((Join-Path $out "$($a.name).bmp"), [System.Drawing.Imaging.ImageFormat]::Bmp)
  $crop.Dispose()
}
$atlas.Dispose()
