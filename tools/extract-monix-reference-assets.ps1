[CmdletBinding()]
param(
    [string]$Source = '',
    [string]$Output = ''
)

$ErrorActionPreference = 'Stop'
Add-Type -AssemblyName System.Drawing

if ([string]::IsNullOrWhiteSpace($Source)) {
    $Source = Join-Path $PSScriptRoot '..\src\windows\desktop\Monix.Desktop\Assets\Reference\Monix-CRT-Reference.png'
}
if ([string]::IsNullOrWhiteSpace($Output)) {
    $Output = Join-Path $PSScriptRoot '..\src\windows\desktop\Monix.Desktop\Assets\Extracted\Reference'
}

$sourcePath = [System.IO.Path]::GetFullPath($Source)
$outputPath = [System.IO.Path]::GetFullPath($Output)
if (-not (Test-Path -LiteralPath $sourcePath)) {
    throw "Reference image not found: $sourcePath"
}
New-Item -ItemType Directory -Force -Path $outputPath | Out-Null

$bitmap = [System.Drawing.Bitmap]::FromFile($sourcePath)
try {
    $regions = [ordered]@{
        '00-title-strip'             = @(28, 24, 1480, 52)
        '01-left-navigation'         = @(31, 82, 246, 298)
        '02-left-core-status'        = @(31, 390, 207, 181)
        '03-left-system-info'        = @(31, 578, 207, 183)
        '04-overview-metric-cards'   = @(277, 82, 789, 225)
        '05-performance-graph'       = @(277, 309, 789, 229)
        '06-top-processes'           = @(277, 540, 531, 216)
        '07-gpu-frame-time'          = @(810, 540, 257, 131)
        '08-memory-usage'            = @(810, 672, 257, 84)
        '09-event-stream'            = @(1069, 81, 429, 343)
        '10-system-status'           = @(1069, 426, 429, 176)
        '11-disk-usage'              = @(1069, 604, 429, 153)
        '12-log-console'             = @(277, 759, 1221, 178)
        '13-status-footer'           = @(30, 941, 1476, 63)
        '14-monix-pixel-mark'        = @(72, 814, 140, 111)
        '15-selected-navigation-row' = @(58, 134, 205, 31)
        '16-cpu-metric-card'         = @(294, 130, 175, 163)
        '17-memory-metric-card'      = @(478, 130, 199, 163)
        '18-gpu-metric-card'         = @(678, 130, 181, 163)
        '19-network-metric-card'     = @(863, 130, 181, 163)
        '20-performance-plot-area'   = @(337, 355, 535, 149)
        '21-gpu-frame-time-plot'     = @(848, 613, 204, 47)
    }

    $manifest = foreach ($entry in $regions.GetEnumerator()) {
        $r = $entry.Value
        $x, $y, $width, $height = $r
        if ($x -lt 0 -or $y -lt 0 -or ($x + $width) -gt $bitmap.Width -or ($y + $height) -gt $bitmap.Height) {
            throw "Crop '$($entry.Key)' is outside the $($bitmap.Width)x$($bitmap.Height) source."
        }

        $rectangle = New-Object System.Drawing.Rectangle($x, $y, $width, $height)
        $crop = $bitmap.Clone($rectangle, $bitmap.PixelFormat)
        try {
            $destination = Join-Path $outputPath ($entry.Key + '.png')
            $crop.Save($destination, [System.Drawing.Imaging.ImageFormat]::Png)
        }
        finally {
            $crop.Dispose()
        }

        [PSCustomObject]@{
            asset = ($entry.Key + '.png')
            source = [System.IO.Path]::GetFileName($sourcePath)
            x = $x
            y = $y
            width = $width
            height = $height
            extraction = 'Lossless rectangular pixel crop; no redraw, recolor, resampling, or transparency key.'
            sha256 = (Get-FileHash -LiteralPath (Join-Path $outputPath ($entry.Key + '.png')) -Algorithm SHA256).Hash
        }
    }

    $document = [PSCustomObject]@{
        source = [System.IO.Path]::GetFileName($sourcePath)
        sourceWidth = $bitmap.Width
        sourceHeight = $bitmap.Height
        sourceSha256 = (Get-FileHash -LiteralPath $sourcePath -Algorithm SHA256).Hash
        colorHandling = 'Source RGB/RGBA pixels are preserved; crops are PNG.'
        assets = @($manifest)
    }
    $document | ConvertTo-Json -Depth 6 | Set-Content -LiteralPath (Join-Path $outputPath 'asset-manifest.json') -Encoding UTF8
    Write-Host "Extracted $($regions.Count) reference assets from $($bitmap.Width)x$($bitmap.Height) image."
    Write-Host "Manifest: $(Join-Path $outputPath 'asset-manifest.json')"
}
finally {
    $bitmap.Dispose()
}
