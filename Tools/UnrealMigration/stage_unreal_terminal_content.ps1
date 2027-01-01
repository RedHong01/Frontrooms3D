[CmdletBinding()]
param(
    [Parameter(Mandatory = $true)][string]$UnityRoot,
    [Parameter(Mandatory = $true)][string]$UnrealProject
)

$ErrorActionPreference = 'Stop'
$source = Join-Path ([IO.Path]::GetFullPath($UnityRoot)) 'Assets\Resources\Terminal'
$target = Join-Path ([IO.Path]::GetFullPath($UnrealProject)) 'Content\FrontRooms\RuntimeData\Terminal'
[IO.Directory]::CreateDirectory($target) | Out-Null

# The offices' four programs, and the two of the computer behind the first room's counter: before and after the sign-in.
$programs = [ordered]@{ interoffice = 2; terminal_1 = 2; terminal_2 = 2; terminal_3 = 2; terminal_20 = 4; terminal_21 = 6 }
function Copy-Programs([string]$From, [string]$To) {
    [IO.Directory]::CreateDirectory($To) | Out-Null
    foreach ($name in $programs.Keys) {
        $filename = Join-Path $From "$name.json"
        $data = Get-Content -Raw -Encoding UTF8 -LiteralPath $filename | ConvertFrom-Json
        if (!$data.program -or $data.memos.Count -ne $programs[$name]) { throw "Invalid terminal content at $filename" }
        [IO.File]::Copy($filename, (Join-Path $To "$name.json"), $true)
    }
}
Copy-Programs (Join-Path $source 'Content') $target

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
$locales = @('de', 'es', 'fr', 'ja', 'ko', 'pt-BR', 'ru', 'zh-Hans', 'zh-Hant')
foreach ($locale in $locales) {
    $json = Join-Path $faceSource "$locale.json"
    $description = Get-Content -Raw -Encoding UTF8 -LiteralPath $json | ConvertFrom-Json
    $fullWidth = $locale -in @('ja', 'ko', 'zh-Hans', 'zh-Hant')
    if (!$description.big -or [bool]$description.wide -ne $fullWidth -or (!$fullWidth -and !$description.half)) {
        throw "Unexpected face description at $json"
    }
    Write-BitmapInk (Join-Path $faceSource "$locale.png") (Join-Path $faceTarget "$locale.bin")
    [IO.File]::Copy($json, (Join-Path $faceTarget "$locale.json"), $true)
    Copy-Programs (Join-Path $localeContent "$locale/Terminal/Content") (Join-Path $target "WorldText/$locale")
}

Write-Output "Staged $($programs.Count) terminal programs in English and $($locales.Count) languages, and their bitmap faces in $target"
