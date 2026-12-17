param([string]$In, [string]$Out)
# Decodes a JXR (NVIDIA HDR screenshot, scRGB) to raw little-endian RGBA float32 + a .txt with width height.
Add-Type -AssemblyName PresentationCore
$stream = [System.IO.File]::OpenRead($In)
try {
    $dec = [System.Windows.Media.Imaging.BitmapDecoder]::Create($stream, [System.Windows.Media.Imaging.BitmapCreateOptions]::PreservePixelFormat, [System.Windows.Media.Imaging.BitmapCacheOption]::OnLoad)
    $frame = $dec.Frames[0]
    "source format: $($frame.Format)"
    $conv = New-Object System.Windows.Media.Imaging.FormatConvertedBitmap($frame, [System.Windows.Media.PixelFormats]::Rgba128Float, $null, 0)
    $w = $conv.PixelWidth; $h = $conv.PixelHeight
    $stride = $w * 16
    $buf = New-Object byte[] ($stride * $h)
    $conv.CopyPixels($buf, $stride, 0)
    [System.IO.File]::WriteAllBytes($Out, $buf)
    Set-Content -Path ($Out + '.txt') -Value "$w $h"
    "decoded $w x $h"
} finally { $stream.Close() }
