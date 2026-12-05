[CmdletBinding()]
param(
    [string] $DotNet = 'dotnet',
    [string] $Runtime = 'win-x64'
)

$ErrorActionPreference = 'Stop'
$repo = [IO.Path]::GetFullPath((Join-Path $PSScriptRoot '../..'))
$project = Join-Path $PSScriptRoot 'FrontRoomsWallRowsNative.csproj'
$sourcePath = Join-Path $repo 'Assets/Scripts/FrontRoomsMap/FrontRoomsMapWorld.WallRows.cs'
$gridPath = Join-Path $repo 'Assets/Scripts/FrontRoomsMap/FrontRoomsMap.cs'
$unitsPath = Join-Path $repo 'Assets/Scripts/FrontRoomsMap/FrontRoomsModuleUnits.cs'
$cli = Get-Command $DotNet -ErrorAction Stop
$sdks = & $cli.Source --list-sdks
if ($LASTEXITCODE -ne 0 -or -not ($sdks -match '^10\.')) {
    throw '.NET SDK 10 is required for native wall-row compilation.'
}
function Get-SourceSection($Text, $Begin, $End) {
    $first = $Text.IndexOf($Begin, [StringComparison]::Ordinal)
    $last = $Text.IndexOf($End, [StringComparison]::Ordinal)
    if ($first -lt 0 -or $last -le $first) { throw "The Unity wall-row declaration $Begin changed." }
    return $Text.Substring($first, $last - $first)
}
function Get-FloatLiteral($Path, $Name) {
    $match = [Regex]::Match([IO.File]::ReadAllText($Path), "const float $([Regex]::Escape($Name))\s*=\s*(\d*\.?\d+f)")
    if (!$match.Success) { throw "Unity no longer declares $Name as a float literal in $Path" }
    return $match.Groups[1].Value
}

$source = [IO.File]::ReadAllText($sourcePath)
$layout = [Regex]::Match($source, '(?m)^    public const int WallRowBins = [^;]+;').Value
if (!$layout) { throw 'Wall-row texture dimensions are missing.' }
$constants = Get-SourceSection $source '    const int WrK =' '    static readonly int WrRowsId'
$cellSize = Get-FloatLiteral $gridPath 'CellSize'
$wall = Get-FloatLiteral $unitsPath 'WallThickness'
$constants = $constants.Replace('MapGrid.CellSize', $cellSize).Replace('ModuleUnits.WallHalf', "($wall * .5f)")
$job = Get-SourceSection $source '    internal struct WrCellRec' '    // ================================================================================================ the map side'
$job = $job -replace '(?m)^    \[BurstCompile[^\r\n]+\r?\n', ''
$job = $job -replace '\[(?:ReadOnly|NativeDisableParallelForRestriction)\] public NativeArray<', 'public Span<'
$job = $job.Replace('internal struct WallRowJob : IJobParallelFor', 'internal ref struct WallRowJob')
if ($job -match 'NativeArray|IJobParallelFor|UnityEngine|Mathf') { throw 'The source wall-row job has an unsupported Unity dependency.' }

$lf = [string][char]10
$utf8 = [Text.UTF8Encoding]::new($false)
$buildRoot = Join-Path $repo 'Migration/Unreal/Saved/WallRowsNative'
$output = Join-Path $buildRoot $Runtime
$intermediate = Join-Path $buildRoot 'Build'
New-Item -ItemType Directory -Path $intermediate -Force | Out-Null
$generated = Join-Path $intermediate 'ExtractedWallRowsJob.cs'
$declarations = @('using System;', 'using System.Runtime.InteropServices;', '', 'internal static partial class FrontRoomsWallRowsNative', '{')
$adapted = ($declarations -join $lf) + $lf + $layout + $lf + $constants + $job + '}' + $lf
[IO.File]::WriteAllText($generated, $adapted.Replace(([string][char]13 + [char]10), $lf), $utf8)
$publishArgs = @('publish', $project, '-r', $Runtime, '-c', 'Release', '-o', $output, '--artifacts-path', $intermediate,
    "-p:FrontRoomsWallRowsSource=$generated", '--source', 'https://api.nuget.org/v3/index.json', '--nologo')
& $cli.Source @publishArgs
if ($LASTEXITCODE -ne 0) { throw 'Native wall-row compilation failed.' }

$name = if ($Runtime.StartsWith('win-')) { 'FrontRoomsWallRowsNative.dll' }
    elseif ($Runtime.StartsWith('osx-')) { 'FrontRoomsWallRowsNative.dylib' }
    else { 'FrontRoomsWallRowsNative.so' }
$library = Join-Path $output $name
if (!(Test-Path -LiteralPath $library -PathType Leaf)) { throw "Native wall-row output is missing: $library" }
$inputs = @($sourcePath, $gridPath, $unitsPath, $project, $PSCommandPath, (Join-Path $PSScriptRoot 'FrontRoomsWallRowsNative.cs'))
$manifest = [ordered]@{
    schema = 'frontrooms.unreal.wall-rows-native-build'
    abi = 1
    runtime = $Runtime
    library = $name
    librarySha256 = (Get-FileHash -LiteralPath $library -Algorithm SHA256).Hash.ToLowerInvariant()
    sources = @($inputs | ForEach-Object {
        [ordered]@{
            path = $_.Substring($repo.Length + 1).Replace('\', '/')
            sha256 = (Get-FileHash -LiteralPath $_ -Algorithm SHA256).Hash.ToLowerInvariant()
        }
    })
}
$reportPath = Join-Path $output 'source-sha256.json'
[IO.File]::WriteAllText($reportPath, (($manifest | ConvertTo-Json -Depth 5) + $lf).Replace(([string][char]13 + [char]10), $lf), $utf8)
Write-Output $library
Write-Output $reportPath
