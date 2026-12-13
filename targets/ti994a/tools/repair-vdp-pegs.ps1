param(
    [Parameter(Mandatory = $false)]
    [string]$InputPath = (Join-Path $PSScriptRoot '..\..\..\assets\source\branding\title-screen-fullcolor.png'),

    [Parameter(Mandatory = $false)]
    [string]$OutputPath = (Join-Path $PSScriptRoot '..\assets\branding\title-screen-vdp-corrected.png')
)

Set-StrictMode -Version Latest
$ErrorActionPreference = 'Stop'

Add-Type -AssemblyName System.Drawing

function ConvertFrom-HexColor {
    param([Parameter(Mandatory = $true)][string]$Hex)

    $value = $Hex.TrimStart('#')
    if ($value.Length -ne 6) {
        throw "Expected a six-digit RGB color, received '$Hex'."
    }

    return [System.Drawing.Color]::FromArgb(
        [Convert]::ToInt32($value.Substring(0, 2), 16),
        [Convert]::ToInt32($value.Substring(2, 2), 16),
        [Convert]::ToInt32($value.Substring(4, 2), 16)
    )
}

$palette = @{
    Black      = ConvertFrom-HexColor '000000'
    Board      = ConvertFrom-HexColor 'D0C050'
    Magenta    = ConvertFrom-HexColor 'C858B8'
    Cyan       = ConvertFrom-HexColor '40E8F0'
    LightBlue  = ConvertFrom-HexColor '7870F8'
    LightYellow = ConvertFrom-HexColor 'E0C880'
    LightGreen = ConvertFrom-HexColor '58D878'
    MediumRed  = ConvertFrom-HexColor 'F85050'
    White      = ConvertFrom-HexColor 'F8F8F8'
    DarkRed    = ConvertFrom-HexColor 'D05048'
    DarkBlue   = ConvertFrom-HexColor '5050E8'
    DarkGreen  = ConvertFrom-HexColor '20B038'
    Gray       = ConvertFrom-HexColor 'C8C8C8'
}

$pegs = @(
    [pscustomobject]@{ Position = 1; X = 128; Y = 72;  Main = $palette.Magenta;     Shade = $palette.DarkRed },
    [pscustomobject]@{ Position = 2; X = 108; Y = 102; Main = $palette.Cyan;        Shade = $palette.DarkBlue },
    [pscustomobject]@{ Position = 4; X = 91;  Y = 130; Main = $palette.LightBlue;   Shade = $palette.DarkBlue },
    [pscustomobject]@{ Position = 5; X = 128; Y = 130; Main = $palette.LightYellow; Shade = $palette.DarkRed },
    [pscustomobject]@{ Position = 6; X = 165; Y = 130; Main = $palette.LightGreen;  Shade = $palette.DarkGreen },
    [pscustomobject]@{ Position = 8; X = 108; Y = 160; Main = $palette.MediumRed;   Shade = $palette.DarkRed },
    [pscustomobject]@{ Position = 10; X = 186; Y = 160; Main = $palette.White;      Shade = $palette.Gray }
)

$holes = @(
    [pscustomobject]@{ Position = 3; X = 147; Y = 102 },
    [pscustomobject]@{ Position = 7; X = 70;  Y = 160 },
    [pscustomobject]@{ Position = 9; X = 147; Y = 160 }
)

$source = [System.Drawing.Bitmap]::FromFile((Resolve-Path -LiteralPath $InputPath))
try {
    if ($source.Width -ne 256 -or $source.Height -ne 192) {
        throw "Expected a 256x192 source image, received $($source.Width)x$($source.Height)."
    }

    $bitmap = [System.Drawing.Bitmap]::new($source)
}
finally {
    $source.Dispose()
}

function Set-PixelSafe {
    param(
        [Parameter(Mandatory = $true)][int]$X,
        [Parameter(Mandatory = $true)][int]$Y,
        [Parameter(Mandatory = $true)][System.Drawing.Color]$Color
    )

    if ($X -ge 0 -and $X -lt $bitmap.Width -and $Y -ge 0 -and $Y -lt $bitmap.Height) {
        $bitmap.SetPixel($X, $Y, $Color)
    }
}

function Clear-PatternRows {
    param(
        [Parameter(Mandatory = $true)][int]$MinX,
        [Parameter(Mandatory = $true)][int]$MaxX,
        [Parameter(Mandatory = $true)][int]$MinY,
        [Parameter(Mandatory = $true)][int]$MaxY
    )

    $firstSegment = [Math]::Floor($MinX / 8) * 8
    $lastSegment = [Math]::Floor($MaxX / 8) * 8

    for ($y = $MinY; $y -le $MaxY; $y++) {
        for ($segmentX = $firstSegment; $segmentX -le $lastSegment; $segmentX += 8) {
            for ($x = $segmentX; $x -lt ($segmentX + 8); $x++) {
                Set-PixelSafe -X $x -Y $y -Color $palette.Board
            }
        }
    }
}

function Draw-Peg {
    param([Parameter(Mandatory = $true)]$Peg)

    # Each scanline contains either the main peg color or the shade, never both.
    # This leaves the board background as the only other color in the 8-pixel row.
    $rows = @(
        [pscustomobject]@{ Dy = -4; MinDx = -2; MaxDx = 2;  Color = $Peg.Main },
        [pscustomobject]@{ Dy = -3; MinDx = -3; MaxDx = 3;  Color = $Peg.Main },
        [pscustomobject]@{ Dy = -2; MinDx = -4; MaxDx = 4;  Color = $Peg.Main },
        [pscustomobject]@{ Dy = -1; MinDx = -4; MaxDx = 4;  Color = $Peg.Main },
        [pscustomobject]@{ Dy = 0;  MinDx = -4; MaxDx = 4;  Color = $Peg.Main },
        [pscustomobject]@{ Dy = 1;  MinDx = -4; MaxDx = 4;  Color = $Peg.Main },
        [pscustomobject]@{ Dy = 2;  MinDx = -4; MaxDx = 4;  Color = $Peg.Main },
        [pscustomobject]@{ Dy = 3;  MinDx = -3; MaxDx = 3;  Color = $Peg.Shade },
        [pscustomobject]@{ Dy = 4;  MinDx = -2; MaxDx = 2;  Color = $Peg.Shade }
    )

    Clear-PatternRows -MinX ($Peg.X - 6) -MaxX ($Peg.X + 6) -MinY ($Peg.Y - 6) -MaxY ($Peg.Y + 6)

    foreach ($row in $rows) {
        for ($dx = $row.MinDx; $dx -le $row.MaxDx; $dx++) {
            Set-PixelSafe -X ($Peg.X + $dx) -Y ($Peg.Y + $row.Dy) -Color $row.Color
        }
    }
}

function Draw-Hole {
    param([Parameter(Mandatory = $true)]$Hole)

    $rows = @(
        [pscustomobject]@{ Dy = -2; MinDx = -1; MaxDx = 1 },
        [pscustomobject]@{ Dy = -1; MinDx = -2; MaxDx = 2 },
        [pscustomobject]@{ Dy = 0;  MinDx = -2; MaxDx = 2 },
        [pscustomobject]@{ Dy = 1;  MinDx = -2; MaxDx = 2 },
        [pscustomobject]@{ Dy = 2;  MinDx = -1; MaxDx = 1 }
    )

    Clear-PatternRows -MinX ($Hole.X - 4) -MaxX ($Hole.X + 4) -MinY ($Hole.Y - 4) -MaxY ($Hole.Y + 4)

    foreach ($row in $rows) {
        for ($dx = $row.MinDx; $dx -le $row.MaxDx; $dx++) {
            Set-PixelSafe -X ($Hole.X + $dx) -Y ($Hole.Y + $row.Dy) -Color $palette.Black
        }
    }
}

# Remove the cyan pixels that formed the original long curved arrow. Peg 2 is
# redrawn below, so including its rightmost cyan edge in this cleanup is safe.
for ($y = 103; $y -le 157; $y++) {
    for ($x = 112; $x -le 151; $x++) {
        if ($bitmap.GetPixel($x, $y).ToArgb() -eq $palette.Cyan.ToArgb()) {
            Set-PixelSafe -X $x -Y $y -Color $palette.Board
        }
    }
}

# A short, gameplay-friendly arrow from position 2 toward position 5. The
# arrow begins outside peg 2 and stops several pixels before peg 5.
$straightArrow = @(
    @(112, 106),
    @(113, 107), @(114, 107),
    @(114, 108),
    @(115, 109), @(116, 109),
    @(116, 110),
    @(117, 111), @(118, 111),
    @(118, 112),
    @(119, 113), @(120, 113),
    @(120, 114),
    @(121, 115), @(122, 115),
    @(122, 116),
    @(123, 117), @(124, 117),
    @(124, 118),
    @(125, 119),
    @(124, 120), @(125, 120),
    @(123, 121), @(124, 121), @(125, 121),
    @(122, 122), @(123, 122), @(124, 122), @(125, 122),
    @(125, 123)
)

# Clear only the 8-pixel pattern rows used by the new arrow. This guarantees
# that each of those rows contains yellow plus cyan and nothing else.
$arrowPatternRows = New-Object 'System.Collections.Generic.HashSet[string]'
foreach ($point in $straightArrow) {
    $segmentX = [Math]::Floor($point[0] / 8) * 8
    $key = "$($point[1]):$segmentX"
    if ($arrowPatternRows.Add($key)) {
        Clear-PatternRows -MinX $segmentX -MaxX ($segmentX + 7) -MinY $point[1] -MaxY $point[1]
    }
}

foreach ($peg in $pegs) {
    Draw-Peg -Peg $peg
}

foreach ($hole in $holes) {
    Draw-Hole -Hole $hole
}

foreach ($point in $straightArrow) {
    Set-PixelSafe -X $point[0] -Y $point[1] -Color $palette.Cyan
}

$outputDirectory = Split-Path -Parent $OutputPath
if (-not (Test-Path -LiteralPath $outputDirectory)) {
    New-Item -ItemType Directory -Path $outputDirectory | Out-Null
}

try {
    $bitmap.Save($OutputPath, [System.Drawing.Imaging.ImageFormat]::Png)
}
finally {
    $bitmap.Dispose()
}

Write-Output "Wrote $OutputPath"
