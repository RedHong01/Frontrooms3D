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
$face = [Drawing.Bitmap]::new((Join-Path $source 'TerminalFace.png'))
try {
    if ($face.Width -ne 128 -or $face.Height -ne 320) { throw 'Unexpected Unity terminal face dimensions' }
    $ink = [byte[]]::new($face.Width * $face.Height)
    for ($y = 0; $y -lt $face.Height; $y++) {
        for ($x = 0; $x -lt $face.Width; $x++) {
            if ($face.GetPixel($x, $y).R -gt 127) { $ink[$y * $face.Width + $x] = 1 }
        }
    }
    [IO.File]::WriteAllBytes((Join-Path $target 'TerminalFace.bin'), $ink)
}
finally {
    $face.Dispose()
}
Write-Output "Staged four authored terminal programs and the CP437 face in $target"
