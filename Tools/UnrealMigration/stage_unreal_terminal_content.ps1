[CmdletBinding()]
param(
    [Parameter(Mandatory = $true)][string]$UnityRoot,
    [Parameter(Mandatory = $true)][string]$UnrealProject
)

$ErrorActionPreference = 'Stop'
$source = Join-Path ([IO.Path]::GetFullPath($UnityRoot)) 'Assets\Resources\Terminal'
$target = Join-Path ([IO.Path]::GetFullPath($UnrealProject)) 'Content\FrontRooms\RuntimeData\Terminal'
[IO.Directory]::CreateDirectory($target) | Out-Null
foreach ($name in @('interoffice', 'terminal_1', 'terminal_2', 'terminal_3')) {
    $filename = Join-Path (Join-Path $source 'Content') ($name + '.json')
    $data = (Get-Content -Raw -LiteralPath $filename) | ConvertFrom-Json
    if (!$data.program -or $data.memos.Count -ne 2) { throw "Invalid terminal content at $filename" }
    [IO.File]::Copy($filename, (Join-Path $target ($name + '.json')), $true)
}

Add-Type -AssemblyName System.Drawing
function Write-BitmapInk([string]$InputFile, [string]$OutputFile, [int]$ExpectedHeight = 0) {
    $bitmap = [Drawing.Bitmap]::new($InputFile)
    try {
        if ($bitmap.Width -ne 128 -or ($ExpectedHeight -gt 0 -and $bitmap.Height -ne $ExpectedHeight)) {
            throw "Unexpected Unity terminal face dimensions at $InputFile"
        }
        $ink = [byte[]]::new($bitmap.Width * $bitmap.Height)
        for ($y = 0; $y -lt $bitmap.Height; $y++) {
            for ($x = 0; $x -lt $bitmap.Width; $x++) {
                if ($bitmap.GetPixel($x, $y).R -gt 127) { $ink[$y * $bitmap.Width + $x] = 1 }
            }
        }
        [IO.File]::WriteAllBytes($OutputFile, $ink)
    }
    finally {
        $bitmap.Dispose()
    }
}

Write-BitmapInk (Join-Path $source 'TerminalFace.png') (Join-Path $target 'TerminalFace.bin') 320

$faceSource = Join-Path $source 'Faces'
$faceTarget = Join-Path $target 'Faces'
[IO.Directory]::CreateDirectory($faceTarget) | Out-Null
$localeContent = Join-Path ([IO.Path]::GetFullPath($UnityRoot)) 'Assets/Resources/WorldText'
$locales = @('de', 'es', 'fr', 'pt-BR', 'ru')
foreach ($locale in $locales) {
    $json = Join-Path $faceSource "$locale.json"
    $description = Get-Content -Raw -LiteralPath $json | ConvertFrom-Json
    if (!$description.half -or $description.wide -or !$description.big) {
        throw "Unexpected half-width face description at $json"
    }
    Write-BitmapInk (Join-Path $faceSource "$locale.png") (Join-Path $faceTarget "$locale.bin")
    [IO.File]::Copy($json, (Join-Path $faceTarget "$locale.json"), $true)

    $contentSource = Join-Path $localeContent "$locale/Terminal/Content"
    $contentTarget = Join-Path $target "WorldText/$locale"
    [IO.Directory]::CreateDirectory($contentTarget) | Out-Null
    foreach ($name in @('interoffice', 'terminal_1', 'terminal_2', 'terminal_3')) {
        $filename = Join-Path $contentSource "$name.json"
        $data = Get-Content -Raw -LiteralPath $filename | ConvertFrom-Json
        if (!$data.program -or $data.memos.Count -ne 2) { throw "Invalid terminal content at $filename" }
        [IO.File]::Copy($filename, (Join-Path $contentTarget "$name.json"), $true)
    }
}

Write-Output "Staged four authored terminal programs, their five screen localizations, and six bitmap faces in $target"
