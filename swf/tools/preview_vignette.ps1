# Composites the (black + alpha) vignette texture over a mid-gray background so
# its shape is visible for review. Not part of the shipped mod; a dev preview.
$ErrorActionPreference = "Stop"
Add-Type -AssemblyName System.Drawing

$src = "E:\Fallout 4 Modding\F4SE\FPCameraOverhaul\assets\textures\FPCOVignette.png"
$out = "E:\Fallout 4 Modding\F4SE\FPCameraOverhaul\assets\textures\FPCOVignette_preview.png"

$img = [System.Drawing.Image]::FromFile($src)
$bg = New-Object System.Drawing.Bitmap($img.Width, $img.Height)
$g = [System.Drawing.Graphics]::FromImage($bg)
$g.Clear([System.Drawing.Color]::FromArgb(255, 150, 150, 150))
$g.DrawImage($img, 0, 0, $img.Width, $img.Height)
$bg.Save($out, [System.Drawing.Imaging.ImageFormat]::Png)
$g.Dispose()
$bg.Dispose()
$img.Dispose()
Write-Output ("Preview: {0}" -f $out)
