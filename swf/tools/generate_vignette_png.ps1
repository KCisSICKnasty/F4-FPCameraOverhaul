# Bakes the vignette texture (FPCOVignette.png) used by the ImGui overlay.
#
# The plugin no longer renders the vignette through Scaleform (every bitmap
# path in a loose SWF failed: nothing rendered, or a full-screen green square).
# Instead the vignette is a normal RGBA texture drawn full-screen each frame by
# F4SE Menu Framework's ImGui HUD layer (see Menu.cpp / CameraSettle.cpp). This
# script produces that texture.
#
# Pixel format expected by the draw code:
#   RGB   = black (0,0,0)                -> the darkening colour
#   Alpha = 0 in the centre, ramping to  -> coverage of the darkening
#           255 at the screen edges
# The draw call tints with IM_COL32(255,255,255, strength*255), so the baked
# alpha defines the falloff SHAPE and the runtime strength scales the whole
# thing. Because the darkening lives in the 8-bit alpha channel, a smooth ramp
# would band; a small zero-mean dither is added inside the transition band to
# break that up (the whole reason we moved off the vector gradient).
#
# Shape: an elliptical (radial) vignette, tight to the edges. The trick to make
# an ellipse actually hug the edges is the normalization: coordinates are scaled
# by HALF the screen size, so the edge midpoints sit at radius 1 and the corners
# at radius ~1.414. (The earlier ellipse used oversized radii, which pushed the
# edges to a low radius so the top/bottom never darkened.)
#   u = (x - centre) / (width/2)    -> +-1 at left/right edges
#   v = (y - centre) / (height/2)   -> +-1 at top/bottom edges
#   r = sqrt(u*u + v*v)             -> 0 centre, 1 at edge midpoints, ~1.414 corners
# Darkening ramps from innerRatio (clear) to outerRatio (fully opaque). With
# innerRatio near the edge and outerRatio ~1, the clear oval fills most of the
# screen and the darkening stays in a thin elliptical rim; corners (r > outer)
# are the darkest. rampGamma < 1 makes the band darker; a zero-mean dither over
# the band breaks 8-bit alpha banding. Resolution-independent (u,v normalized);
# 1080p keeps the dither fine when stretched to higher display resolutions.

$ErrorActionPreference = "Stop"
Add-Type -AssemblyName System.Drawing

# --- output locations ---------------------------------------------------------
# Source of truth kept in the repo, plus a deploy copy into the MO2 mod folder
# under Textures\ so it virtualises to Data\Textures\ at runtime.
$pluginRoot = Split-Path -Parent (Split-Path -Parent (Split-Path -Parent $MyInvocation.MyCommand.Path))
$repoOutDir = Join-Path $pluginRoot "assets\textures"
$repoOut    = Join-Path $repoOutDir "FPCOVignette.png"
$modRoot    = "F:\Modlists\LoreOut\mods\FP Camera Overhaul"
$modTexDir  = Join-Path $modRoot "Textures\FPCameraOverhaul"

# --- geometry -----------------------------------------------------------------
$stageW = 1920
$stageH = 1080
$centerX = $stageW / 2.0
$centerY = $stageH / 2.0
$halfW = $stageW / 2.0
$halfH = $stageH / 2.0
# Roundness: 0 = full screen-aspect ellipse (as wide as 16:9), 1 = perfect circle.
# Values in between narrow the oval horizontally to make it rounder. The
# horizontal normalization denominator is lerped from halfW (ellipse) toward
# halfH (circle) by this amount.
$roundness = 0.30
$hHalf = $halfW - $roundness * ($halfW - $halfH)
$innerRatio = 0.85          # clear out to this radius (1.0 = edge midpoints); higher = tighter rim near the edges
$outerRatio = 1.40          # reaches max darkness at/after this radius; higher pushes darkness toward the corners
$ratioSpan = $outerRatio - $innerRatio
$rampGamma = 1.7            # >1 feathers the INNER edge (gentle onset), pushing darkness toward the rim
$maxAlpha = 235.0           # darkest value (<255 = a bit lighter than fully black)
$ditherAmplitude = 14.0     # zero-mean dither across the band to kill 8-bit alpha banding
$blurDownscale = 4          # transition blur: shrink to 1/N then bicubic back up (higher = softer)

$bmp = New-Object System.Drawing.Bitmap($stageW, $stageH, [System.Drawing.Imaging.PixelFormat]::Format32bppArgb)
$rect = New-Object System.Drawing.Rectangle(0, 0, $stageW, $stageH)
$bmpData = $bmp.LockBits($rect, [System.Drawing.Imaging.ImageLockMode]::WriteOnly, [System.Drawing.Imaging.PixelFormat]::Format32bppArgb)

$stride = $bmpData.Stride
$bytes = New-Object byte[] ($stride * $stageH)
$rand = New-Object System.Random(7)

# Per-column u^2 (u = normalized horizontal distance from centre): depends only
# on x, so precompute once and reuse for every row.
$uSqArr = New-Object double[] $stageW
for ($x = 0; $x -lt $stageW; $x++) {
    $u = ($x - $centerX) / $hHalf
    $uSqArr[$x] = $u * $u
}

for ($y = 0; $y -lt $stageH; $y++) {
    $v = ($y - $centerY) / $halfH
    $vSq = $v * $v
    $rowOffset = $y * $stride
    for ($x = 0; $x -lt $stageW; $x++) {
        $radius = [Math]::Sqrt($uSqArr[$x] + $vSq)

        # Smooth gradient only here (no dither yet). We blur this first, then add
        # the dither afterwards so the blur can't average the grain back out.
        if ($radius -le $innerRatio) {
            $alpha = 0.0
        } elseif ($radius -ge $outerRatio) {
            $alpha = $maxAlpha
        } else {
            $t = ($radius - $innerRatio) / $ratioSpan
            $alpha = [Math]::Pow($t, $rampGamma) * $maxAlpha
        }

        $a = [Math]::Round($alpha)
        if ($a -lt 0) { $a = 0 }
        if ($a -gt 255) { $a = 255 }

        $pixelOffset = $rowOffset + ($x * 4)
        # Format32bppArgb byte order in memory is B, G, R, A.
        $bytes[$pixelOffset]     = 0        # B
        $bytes[$pixelOffset + 1] = 0        # G
        $bytes[$pixelOffset + 2] = 0        # R
        $bytes[$pixelOffset + 3] = [byte]$a # A
    }
}

[System.Runtime.InteropServices.Marshal]::Copy($bytes, 0, $bmpData.Scan0, $bytes.Length)
$bmp.UnlockBits($bmpData)

# --- blur the transition ------------------------------------------------------
# Downscale to 1/blurDownscale then bicubic back up: a cheap, native Gaussian-ish
# blur. The clear centre (alpha 0) and solid corners (alpha maxAlpha) are flat,
# so this only actually softens the transition band between them. RGB is 0
# everywhere, so alpha interpolates cleanly (no premultiply colour bleed).
$smallW = [int][Math]::Max(1, $stageW / $blurDownscale)
$smallH = [int][Math]::Max(1, $stageH / $blurDownscale)
$small = New-Object System.Drawing.Bitmap($smallW, $smallH, [System.Drawing.Imaging.PixelFormat]::Format32bppArgb)
$gDown = [System.Drawing.Graphics]::FromImage($small)
$gDown.InterpolationMode = [System.Drawing.Drawing2D.InterpolationMode]::HighQualityBicubic
$gDown.PixelOffsetMode = [System.Drawing.Drawing2D.PixelOffsetMode]::HighQuality
$gDown.DrawImage($bmp, 0, 0, $smallW, $smallH)
$gDown.Dispose()

$gUp = [System.Drawing.Graphics]::FromImage($bmp)
$gUp.InterpolationMode = [System.Drawing.Drawing2D.InterpolationMode]::HighQualityBicubic
$gUp.PixelOffsetMode = [System.Drawing.Drawing2D.PixelOffsetMode]::HighQuality
$gUp.DrawImage($small, 0, 0, $stageW, $stageH)
$gUp.Dispose()
$small.Dispose()

# --- dither the transition ----------------------------------------------------
# Read the blurred alpha back and add a zero-mean dither everywhere the alpha is
# mid-range (skip the flat clear centre and the flat dark corners), to break the
# 8-bit banding the smooth blurred ramp would otherwise show.
$bmpData = $bmp.LockBits($rect, [System.Drawing.Imaging.ImageLockMode]::ReadWrite, [System.Drawing.Imaging.PixelFormat]::Format32bppArgb)
$stride = $bmpData.Stride
$bytes = New-Object byte[] ($stride * $stageH)
[System.Runtime.InteropServices.Marshal]::Copy($bmpData.Scan0, $bytes, 0, $bytes.Length)

$maxByte = [int][Math]::Round($maxAlpha)
for ($y = 0; $y -lt $stageH; $y++) {
    $rowOffset = $y * $stride
    for ($x = 0; $x -lt $stageW; $x++) {
        $pixelOffset = $rowOffset + ($x * 4) + 3   # A byte
        $a = [int]$bytes[$pixelOffset]
        if ($a -gt 1 -and $a -lt ($maxByte - 1)) {
            $a += [int][Math]::Round(($rand.NextDouble() - 0.5) * $ditherAmplitude)
            if ($a -lt 0) { $a = 0 }
            if ($a -gt 255) { $a = 255 }
            $bytes[$pixelOffset] = [byte]$a
            # keep RGB black
            $bytes[$rowOffset + ($x * 4)]     = 0
            $bytes[$rowOffset + ($x * 4) + 1] = 0
            $bytes[$rowOffset + ($x * 4) + 2] = 0
        }
    }
}
[System.Runtime.InteropServices.Marshal]::Copy($bytes, 0, $bmpData.Scan0, $bytes.Length)
$bmp.UnlockBits($bmpData)

New-Item -ItemType Directory -Force -Path $repoOutDir | Out-Null
$bmp.Save($repoOut, [System.Drawing.Imaging.ImageFormat]::Png)
$bmp.Dispose()
Write-Output ("Generated: {0} ({1} bytes)" -f $repoOut, (Get-Item $repoOut).Length)

# Deploy into the mod's Textures folder if the modlist is present.
if (Test-Path $modRoot) {
    New-Item -ItemType Directory -Force -Path $modTexDir | Out-Null
    Copy-Item $repoOut (Join-Path $modTexDir "FPCOVignette.png") -Force
    Write-Output ("Deployed to: {0}" -f $modTexDir)
} else {
    Write-Output ("Mod folder not found, skipped deploy: {0}" -f $modTexDir)
}
