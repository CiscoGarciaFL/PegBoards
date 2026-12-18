param(
    [string]$Source = (Join-Path $PSScriptRoot '..\..\..\assets\source\high-score\high-score-tee-fullcolor-gold-concept.png'),
    [string]$Output = (Join-Path $PSScriptRoot '..\assets\high-score\high-score-tee-fullcolor-gold-80x560.png')
)

$ErrorActionPreference = 'Stop'
Add-Type -AssemblyName System.Drawing

function Get-AlphaBounds {
    param([System.Drawing.Bitmap]$Bitmap)

    $rect = [System.Drawing.Rectangle]::new(0, 0, $Bitmap.Width, $Bitmap.Height)
    $copy = [System.Drawing.Bitmap]::new(
        $Bitmap.Width,
        $Bitmap.Height,
        [System.Drawing.Imaging.PixelFormat]::Format32bppArgb
    )
    $copyGraphics = [System.Drawing.Graphics]::FromImage($copy)
    try {
        $copyGraphics.DrawImageUnscaled($Bitmap, 0, 0)
    }
    finally {
        $copyGraphics.Dispose()
    }

    $data = $copy.LockBits(
        $rect,
        [System.Drawing.Imaging.ImageLockMode]::ReadOnly,
        [System.Drawing.Imaging.PixelFormat]::Format32bppArgb
    )
    try {
        $stride = [Math]::Abs($data.Stride)
        $bytes = [byte[]]::new($stride * $copy.Height)
        [System.Runtime.InteropServices.Marshal]::Copy($data.Scan0, $bytes, 0, $bytes.Length)
        $minX = $copy.Width
        $minY = $copy.Height
        $maxX = -1
        $maxY = -1
        for ($y = 0; $y -lt $copy.Height; $y++) {
            $row = $y * $stride
            for ($x = 0; $x -lt $copy.Width; $x++) {
                if ($bytes[$row + ($x * 4) + 3] -gt 16) {
                    if ($x -lt $minX) { $minX = $x }
                    if ($x -gt $maxX) { $maxX = $x }
                    if ($y -lt $minY) { $minY = $y }
                    if ($y -gt $maxY) { $maxY = $y }
                }
            }
        }
    }
    finally {
        $copy.UnlockBits($data)
        $copy.Dispose()
    }

    if ($maxX -lt $minX -or $maxY -lt $minY) {
        throw 'The source image contains no visible pixels.'
    }
    return [System.Drawing.Rectangle]::new(
        $minX,
        $minY,
        $maxX - $minX + 1,
        $maxY - $minY + 1
    )
}

$sourceBitmap = [System.Drawing.Bitmap]::FromFile((Resolve-Path $Source))
try {
    $sourceBounds = Get-AlphaBounds $sourceBitmap
    $destination = [System.Drawing.Bitmap]::new(
        80,
        560,
        [System.Drawing.Imaging.PixelFormat]::Format32bppArgb
    )
    try {
        $graphics = [System.Drawing.Graphics]::FromImage($destination)
        try {
            $graphics.Clear([System.Drawing.Color]::Transparent)
            $graphics.CompositingMode = [System.Drawing.Drawing2D.CompositingMode]::SourceCopy
            $graphics.CompositingQuality = [System.Drawing.Drawing2D.CompositingQuality]::HighQuality
            $graphics.InterpolationMode = [System.Drawing.Drawing2D.InterpolationMode]::HighQualityBicubic
            $graphics.PixelOffsetMode = [System.Drawing.Drawing2D.PixelOffsetMode]::HighQuality
            $graphics.SmoothingMode = [System.Drawing.Drawing2D.SmoothingMode]::HighQuality
            $graphics.DrawImage(
                $sourceBitmap,
                [System.Drawing.Rectangle]::new(0, 0, 80, 560),
                $sourceBounds.X,
                $sourceBounds.Y,
                $sourceBounds.Width,
                $sourceBounds.Height,
                [System.Drawing.GraphicsUnit]::Pixel
            )
        }
        finally {
            $graphics.Dispose()
        }

        $outputDirectory = Split-Path -Parent $Output
        New-Item -ItemType Directory -Force -Path $outputDirectory | Out-Null
        $destination.Save($Output, [System.Drawing.Imaging.ImageFormat]::Png)
    }
    finally {
        $destination.Dispose()
    }
}
finally {
    $sourceBitmap.Dispose()
}

$result = [System.Drawing.Bitmap]::FromFile((Resolve-Path $Output))
try {
    Write-Output ("{0}: {1}x{2}" -f $Output, $result.Width, $result.Height)
}
finally {
    $result.Dispose()
}
