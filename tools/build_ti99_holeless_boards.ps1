param(
    [string]$SourceDirectory = (Join-Path $PSScriptRoot '..\assets\board-mockups\ti99-source'),
    [string]$OutputDirectory = (Join-Path $PSScriptRoot '..\assets\board-mockups\ti99-256x192')
)

$ErrorActionPreference = 'Stop'
Add-Type -AssemblyName System.Drawing

New-Item -ItemType Directory -Force -Path $OutputDirectory | Out-Null

function Get-ArgbBitmap {
    param([string]$Path)

    $source = [System.Drawing.Bitmap]::FromFile((Resolve-Path $Path))
    try {
        $copy = [System.Drawing.Bitmap]::new(
            $source.Width,
            $source.Height,
            [System.Drawing.Imaging.PixelFormat]::Format32bppArgb
        )
        $graphics = [System.Drawing.Graphics]::FromImage($copy)
        try {
            $graphics.DrawImageUnscaled($source, 0, 0)
        }
        finally {
            $graphics.Dispose()
        }
        return $copy
    }
    finally {
        $source.Dispose()
    }
}

function Get-AlphaBounds {
    param([System.Drawing.Bitmap]$Bitmap)

    $rect = [System.Drawing.Rectangle]::new(0, 0, $Bitmap.Width, $Bitmap.Height)
    $data = $Bitmap.LockBits(
        $rect,
        [System.Drawing.Imaging.ImageLockMode]::ReadOnly,
        [System.Drawing.Imaging.PixelFormat]::Format32bppArgb
    )
    try {
        $stride = [Math]::Abs($data.Stride)
        $bytes = [byte[]]::new($stride * $Bitmap.Height)
        [System.Runtime.InteropServices.Marshal]::Copy($data.Scan0, $bytes, 0, $bytes.Length)

        $minX = $Bitmap.Width
        $minY = $Bitmap.Height
        $maxX = -1
        $maxY = -1
        for ($y = 0; $y -lt $Bitmap.Height; $y++) {
            $row = $y * $stride
            for ($x = 0; $x -lt $Bitmap.Width; $x++) {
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
        $Bitmap.UnlockBits($data)
    }

    if ($maxX -lt $minX -or $maxY -lt $minY) {
        throw 'Source image has no visible pixels.'
    }
    return [System.Drawing.Rectangle]::new($minX, $minY, $maxX - $minX + 1, $maxY - $minY + 1)
}

function New-BoardRegion {
    param([ValidateSet('square', 'cross', 'triangle', 'diamond')][string]$Shape)

    switch ($Shape) {
        'square' {
            return [System.Drawing.Region]::new([System.Drawing.Rectangle]::new(40, 8, 176, 176))
        }
        'cross' {
            $region = [System.Drawing.Region]::new([System.Drawing.Rectangle]::new(88, 8, 80, 176))
            $region.Union([System.Drawing.Rectangle]::new(40, 56, 176, 80))
            return $region
        }
        'triangle' {
            $path = [System.Drawing.Drawing2D.GraphicsPath]::new()
            $path.AddPolygon([System.Drawing.Point[]]@(
                [System.Drawing.Point]::new(128, 8),
                [System.Drawing.Point]::new(16, 184),
                [System.Drawing.Point]::new(240, 184)
            ))
            $region = [System.Drawing.Region]::new($path)
            $path.Dispose()
            return $region
        }
        'diamond' {
            $path = [System.Drawing.Drawing2D.GraphicsPath]::new()
            $path.AddPolygon([System.Drawing.Point[]]@(
                [System.Drawing.Point]::new(128, 8),
                [System.Drawing.Point]::new(192, 96),
                [System.Drawing.Point]::new(128, 184),
                [System.Drawing.Point]::new(64, 96)
            ))
            $region = [System.Drawing.Region]::new($path)
            $path.Dispose()
            return $region
        }
    }
}

function Get-DestinationBounds {
    param([ValidateSet('square', 'cross', 'triangle', 'diamond')][string]$Shape)

    switch ($Shape) {
        'square'   { return [System.Drawing.Rectangle]::new(40, 8, 176, 176) }
        'cross'    { return [System.Drawing.Rectangle]::new(40, 8, 176, 176) }
        'triangle' { return [System.Drawing.Rectangle]::new(16, 8, 224, 176) }
        'diamond'  { return [System.Drawing.Rectangle]::new(64, 8, 128, 176) }
    }
}

function Export-TiBoard {
    param(
        [string]$Source,
        [string]$Output,
        [ValidateSet('square', 'cross', 'triangle', 'diamond')][string]$Shape
    )

    $sourceBitmap = Get-ArgbBitmap $Source
    try {
        $sourceBounds = Get-AlphaBounds $sourceBitmap
        $destinationBounds = Get-DestinationBounds $Shape
        $region = New-BoardRegion $Shape
        $canvas = [System.Drawing.Bitmap]::new(
            256,
            192,
            [System.Drawing.Imaging.PixelFormat]::Format32bppArgb
        )
        try {
            $graphics = [System.Drawing.Graphics]::FromImage($canvas)
            try {
                $graphics.Clear([System.Drawing.Color]::Transparent)
                $graphics.CompositingMode = [System.Drawing.Drawing2D.CompositingMode]::SourceOver
                $graphics.CompositingQuality = [System.Drawing.Drawing2D.CompositingQuality]::HighQuality
                $graphics.InterpolationMode = [System.Drawing.Drawing2D.InterpolationMode]::HighQualityBicubic
                $graphics.PixelOffsetMode = [System.Drawing.Drawing2D.PixelOffsetMode]::HighQuality
                $graphics.SmoothingMode = [System.Drawing.Drawing2D.SmoothingMode]::None

                # An opaque undercoat guarantees the board reaches its exact tile-aligned bounds.
                $undercoat = [System.Drawing.SolidBrush]::new([System.Drawing.Color]::FromArgb(255, 225, 116, 18))
                try {
                    $graphics.FillRegion($undercoat, $region)
                }
                finally {
                    $undercoat.Dispose()
                }

                $graphics.SetClip($region, [System.Drawing.Drawing2D.CombineMode]::Replace)
                $graphics.DrawImage(
                    $sourceBitmap,
                    $destinationBounds,
                    $sourceBounds.X,
                    $sourceBounds.Y,
                    $sourceBounds.Width,
                    $sourceBounds.Height,
                    [System.Drawing.GraphicsUnit]::Pixel
                )
                $graphics.ResetClip()
            }
            finally {
                $graphics.Dispose()
                $region.Dispose()
            }

            # GraphicsPath rasterization samples pixel centers, so a one-pixel polygon
            # tip can otherwise disappear. Pin the visible tips to the intended tile
            # boundaries so the PNG alpha bounds exactly match the authored extents.
            if ($Shape -eq 'triangle') {
                $canvas.SetPixel(128, 8, $canvas.GetPixel(128, 9))
            }
            elseif ($Shape -eq 'diamond') {
                $canvas.SetPixel(128, 8, $canvas.GetPixel(128, 9))
                $canvas.SetPixel(128, 183, $canvas.GetPixel(128, 182))
            }

            $canvas.Save($Output, [System.Drawing.Imaging.ImageFormat]::Png)
        }
        finally {
            $canvas.Dispose()
        }
    }
    finally {
        $sourceBitmap.Dispose()
    }
}

$boards = @(
    @{ Shape = 'square';   Source = 'board-square-holeless-source.png';   Output = 'board-square-no-holes-256x192.png' },
    @{ Shape = 'cross';    Source = 'board-cross-holeless-source.png';    Output = 'board-cross-no-holes-256x192.png' },
    @{ Shape = 'triangle'; Source = 'board-triangle-holeless-source.png'; Output = 'board-triangle-no-holes-256x192.png' },
    @{ Shape = 'diamond';  Source = 'board-diamond-holeless-source.png';  Output = 'board-diamond-no-holes-256x192.png' }
)

foreach ($board in $boards) {
    Export-TiBoard `
        -Source (Join-Path $SourceDirectory $board.Source) `
        -Output (Join-Path $OutputDirectory $board.Output) `
        -Shape $board.Shape
}

Get-ChildItem -LiteralPath $OutputDirectory -Filter '*.png' |
    Sort-Object Name |
    Select-Object Name, Length
