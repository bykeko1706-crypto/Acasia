<#
.SYNOPSIS
    Prepara cualquier imagen en blanco y negro como mapa de bits BMP de 8 bits
    compatible con el modulo AcasiaSplash.
.EXAMPLE
    powershell -ExecutionPolicy Bypass -File .\generar_arbol_bmp.ps1 -ImagenOrigen "mi_arbol.png"
#>
param(
    [Parameter(Mandatory = $true)]
    [string]$ImagenOrigen,

    [string]$SalidaBmp = ".\acasia_splash.bmp",

    [int]$Ancho = 820,

    [int]$Alto = 458,

    [switch]$ConservarHojasEstaticas
)

Set-StrictMode -Version Latest
$ErrorActionPreference = "Stop"

if (-not (Test-Path -LiteralPath $ImagenOrigen)) {
    throw "No se encontro la imagen de origen: $ImagenOrigen"
}

# En BMP de 8 bits cada fila debe ser multiplo de 4 bytes
if ($Ancho -lt 64) { $Ancho = 64 }
if ($Alto -lt 64) { $Alto = 64 }
if ($Ancho % 4 -ne 0) {
    $Ancho = [int]([Math]::Ceiling($Ancho / 4.0) * 4)
}

Add-Type -AssemblyName System.Drawing

$srcOrig = [System.Drawing.Bitmap]::FromFile((Resolve-Path -LiteralPath $ImagenOrigen).Path)
$src = New-Object System.Drawing.Bitmap($srcOrig.Width, $srcOrig.Height, [System.Drawing.Imaging.PixelFormat]::Format32bppArgb)
$gInit = [System.Drawing.Graphics]::FromImage($src)
$gInit.DrawImage($srcOrig, 0, 0, $srcOrig.Width, $srcOrig.Height)
$gInit.Dispose()
$srcOrig.Dispose()

$w = $src.Width
$h = $src.Height

# Detectar la fila de la linea horizontal del suelo
$groundY = [int]($h * 0.84)
$bestRowCount = 0
for ($y = [int]($h * 0.70); $y -lt $h; $y++) {
    $cnt = 0
    for ($x = 0; $x -lt $w; $x++) {
        if ($src.GetPixel($x, $y).R -gt 120) { $cnt++ }
    }
    if ($cnt -gt $bestRowCount) {
        $bestRowCount = $cnt
        $groundY = $y
    }
}

$removedCount = 0
if (-not $ConservarHojasEstaticas) {
    # Separar componentes conexos (8-vecindad) para distinguir el arbol de las hojas sueltas
    $compId = New-Object 'int[,]' $w, $h
    $grid = New-Object 'byte[,]' $w, $h
    for ($y = 0; $y -lt $h; $y++) {
        for ($x = 0; $x -lt $w; $x++) {
            if ($src.GetPixel($x, $y).R -gt 90) { $grid[$x, $y] = 1 }
        }
    }

    $comps = @()
    $qx = New-Object 'System.Collections.Generic.Queue[int]'
    $qy = New-Object 'System.Collections.Generic.Queue[int]'
    $nextId = 1

    for ($y = 0; $y -lt $h; $y++) {
        for ($x = 0; $x -lt $w; $x++) {
            if ($grid[$x, $y] -eq 1 -and $compId[$x, $y] -eq 0) {
                $id = $nextId++
                $compId[$x, $y] = $id
                $qx.Enqueue($x); $qy.Enqueue($y)
                $pixels = New-Object 'System.Collections.Generic.List[int]'
                $minX = $x; $maxX = $x; $minY = $y; $maxY = $y
                while ($qx.Count -gt 0) {
                    $cx = $qx.Dequeue(); $cy = $qy.Dequeue()
                    $pixels.Add(($cy * $w) + $cx)
                    if ($cx -lt $minX) { $minX = $cx }
                    if ($cx -gt $maxX) { $maxX = $cx }
                    if ($cy -lt $minY) { $minY = $cy }
                    if ($cy -gt $maxY) { $maxY = $cy }
                    for ($dy = -1; $dy -le 1; $dy++) {
                        for ($dx = -1; $dx -le 1; $dx++) {
                            $nx = $cx + $dx; $ny = $cy + $dy
                            if ($nx -ge 0 -and $nx -lt $w -and $ny -ge 0 -and $ny -lt $h) {
                                if ($grid[$nx, $ny] -eq 1 -and $compId[$nx, $ny] -eq 0) {
                                    $compId[$nx, $ny] = $id
                                    $qx.Enqueue($nx); $qy.Enqueue($ny)
                                }
                            }
                        }
                    }
                }
                $comps += [pscustomobject]@{
                    Id = $id; Count = $pixels.Count; MinX = $minX; MaxX = $maxX; MinY = $minY; MaxY = $maxY; Pixels = $pixels
                }
            }
        }
    }

    foreach ($c in $comps) {
        $inDropZone = (($c.MinX -ge [int]($w * 0.444) -and $c.MinY -ge [int]($h * 0.367)) -or
                       ($c.MinX -ge [int]($w * 0.332) -and $c.MinY -ge [int]($h * 0.437)) -or
                       ($c.MaxX -le [int]($w * 0.229) -and $c.MinY -ge [int]($h * 0.445)))
        if ($c.Count -le 65 -and $c.MaxY -lt ($groundY - 3) -and $inDropZone) {
            $removedCount++
            foreach ($idx in $c.Pixels) {
                $px = $idx % $w
                $py = [int][Math]::Floor($idx / $w)
                $src.SetPixel($px, $py, [System.Drawing.Color]::FromArgb(255, 0, 0, 0))
                for ($dy = -1; $dy -le 1; $dy++) {
                    for ($dx = -1; $dx -le 1; $dx++) {
                        $nx = $px + $dx; $ny = $py + $dy
                        if ($nx -ge 0 -and $nx -lt $w -and $ny -ge 0 -and $ny -lt $h) {
                            if ($compId[$nx, $ny] -eq 0) {
                                $src.SetPixel($nx, $ny, [System.Drawing.Color]::FromArgb(255, 0, 0, 0))
                            }
                        }
                    }
                }
            }
        }
    }
}

# Escalar al tamano objetivo
$scaled = New-Object System.Drawing.Bitmap($Ancho, $Alto, [System.Drawing.Imaging.PixelFormat]::Format32bppArgb)
$gs = [System.Drawing.Graphics]::FromImage($scaled)
$gs.Clear([System.Drawing.Color]::Black)
$gs.InterpolationMode = [System.Drawing.Drawing2D.InterpolationMode]::HighQualityBicubic
$gs.SmoothingMode = [System.Drawing.Drawing2D.SmoothingMode]::HighQuality
$gs.PixelOffsetMode = [System.Drawing.Drawing2D.PixelOffsetMode]::HighQuality
$gs.DrawImage($src, 0, 0, $Ancho, $Alto)
$gs.Dispose()
$src.Dispose()

# Escribir BMP estandar de 8 bits en escala de grises
$outDir = Split-Path -Parent $SalidaBmp
if ($outDir -and -not (Test-Path -LiteralPath $outDir)) {
    New-Item -ItemType Directory -Path $outDir -Force | Out-Null
}

$imgSize = $Ancho * $Alto
$offBits = 14 + 40 + 1024
$fileSize = $offBits + $imgSize

$fs = [System.IO.File]::Open($SalidaBmp, [System.IO.FileMode]::Create, [System.IO.FileAccess]::Write)
$bw = New-Object System.IO.BinaryWriter($fs)

# BITMAPFILEHEADER (14 bytes)
$bw.Write([byte]0x42)
$bw.Write([byte]0x4D)
$bw.Write([uint32]$fileSize)
$bw.Write([uint16]0)
$bw.Write([uint16]0)
$bw.Write([uint32]$offBits)

# BITMAPINFOHEADER (40 bytes)
$bw.Write([uint32]40)
$bw.Write([int32]$Ancho)
$bw.Write([int32]$Alto)
$bw.Write([uint16]1)
$bw.Write([uint16]8)
$bw.Write([uint32]0)
$bw.Write([uint32]$imgSize)
$bw.Write([int32]0)
$bw.Write([int32]0)
$bw.Write([uint32]256)
$bw.Write([uint32]256)

# Paleta 256 entradas BGRA
for ($i = 0; $i -lt 256; $i++) {
    $b = [byte]$i
    $bw.Write($b); $bw.Write($b); $bw.Write($b); $bw.Write([byte]0)
}

# Filas bottom-up
for ($y = $Alto - 1; $y -ge 0; $y--) {
    $row = New-Object byte[] $Ancho
    for ($x = 0; $x -lt $Ancho; $x++) {
        $p = $scaled.GetPixel($x, $y)
        $lum = [int][Math]::Round(($p.R + $p.G + $p.B) / 3.0)
        if ($lum -lt 8) { $lum = 0 }
        $row[$x] = [byte]$lum
    }
    $bw.Write($row)
}

$bw.Flush()
$bw.Close()
$fs.Close()
$scaled.Dispose()

Write-Output ("Generado: $SalidaBmp (${Ancho}x${Alto}, hojas estaticas retiradas: $removedCount)")
