# Builds FPCOVignette.swf: the vanilla VignetteMenu.swf with ONE edit --
# the SWF header's frameRate raised 30 -> 120 (faster AnimateIn/AnimateOut
# ticks). Everything else (the DefineShape3 radial gradient, the sprite,
# the VignetteMenu AS3 timeline scripts) is byte-identical to vanilla.
#
# Why only the header edit -- history of what was tried and ruled out:
#   The goal was to eliminate the gradient's visible banding ("choppy" edges
#   in the semi-transparent falloff), caused by Scaleform baking the 2-stop
#   radial vector gradient into a fixed-resolution 8-bit ramp texture.
#   Dithering is the only real fix for banding, and dithering needs
#   per-pixel control, i.e. a bitmap. Every bitmap path was tried and FAILS
#   in Fallout 4's runtime (loose, non-gfx-converted) Scaleform:
#     - Runtime AS3 building a BitmapData via setPixel32   -> nothing renders
#     - Compile-time [Embed] of a PNG as a BitmapData       -> nothing renders
#     - Shape bitmap fill via DefineBitsLossless2 (JPEXS)   -> full-screen green
#     - Shape bitmap fill via DefineBitsJPEG3 (JPEXS)       -> full-screen green
#   The identical green from two different bitmap encodings shows Scaleform
#   can't create a texture from an embedded bitmap here and falls back to a
#   default fill color. Only vector shapes + gradient/solid fills and the
#   timeline render correctly from a loose SWF in this game.
#
#   Conclusion: within these constraints the vignette must stay a vector
#   gradient, so this reverts to the render-correct vanilla shape and keeps
#   only the (working, low-risk) framerate bump. The offline dither tooling
#   (tools/generate_vignette_png.ps1, assets/FPCOVignette.png) is left in
#   place as a record and in case a working bitmap path is ever found
#   (e.g. shipping a converted .gfx instead of a raw .swf).
#
# Toolchain (already vendored in this workspace):
#   JPEXS FFDec      -> E:\Fallout 4 Modding\F4SE\PluginTemplate\jpexs-decompiler-master\compiled\ffdec.bat
#   Vanilla base SWF -> D:\Fallout 4 Interface Source\Interface\VignetteMenu.swf

$ErrorActionPreference = "Stop"

$work            = Split-Path -Parent $MyInvocation.MyCommand.Path
$ffdec           = "E:\Fallout 4 Modding\F4SE\PluginTemplate\jpexs-decompiler-master\compiled\ffdec.bat"
$vanilla         = "D:\Fallout 4 Interface Source\Interface\VignetteMenu.swf"
$outDir          = Join-Path $work "out"
$out             = Join-Path $outDir "FPCOVignette.swf"
$targetFrameRate = 120

if (-not (Test-Path $ffdec)) {
    throw "FFDec not found at $ffdec"
}
if (-not (Test-Path $vanilla)) {
    throw "Vanilla VignetteMenu.swf not found at $vanilla"
}

New-Item -ItemType Directory -Force -Path $outDir | Out-Null
if (Test-Path $out) {
    Remove-Item $out -Force
}

& $ffdec -header -set framerate $targetFrameRate $vanilla $out
if ($LASTEXITCODE -ne 0 -or -not (Test-Path $out)) {
    throw "ffdec header rewrite failed (exit code $LASTEXITCODE)."
}

Write-Output ("Built: {0} ({1} bytes)" -f $out, (Get-Item $out).Length)
Write-Output "---- header (expect frameRate=120, 1280x720, frameCount=20) ----"
& $ffdec -header $out

# Deploy into the mod's Interface folder (virtualises to Data/Interface,
# where BSScaleformManager::LoadMovie resolves bare SWF names).
$modInterface = "F:\Modlists\LoreOut\mods\FP Camera Overhaul\Interface"
if (Test-Path (Split-Path $modInterface -Parent)) {
    New-Item -ItemType Directory -Force -Path $modInterface | Out-Null
    Copy-Item $out (Join-Path $modInterface "FPCOVignette.swf") -Force
    Write-Output ("Deployed to: {0}" -f $modInterface)
}
