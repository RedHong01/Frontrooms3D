[CmdletBinding()]
param(
    [string]$Root = (Join-Path $PSScriptRoot '../..'),
    [string]$UnityRoot,
    [string]$UnitySource,
    [string]$UnrealEditorCmd,
    [switch]$ComposeOnly,
    [switch]$RepeatImport,
    [switch]$StationPaper,
    [string]$OutputRoot
)

$ErrorActionPreference = 'Stop'
$Root = (Resolve-Path -LiteralPath $Root).ProviderPath
if (!$UnityRoot) { $UnityRoot = $Root }
$source = (Resolve-Path -LiteralPath $UnityRoot).ProviderPath
$projectDir = Join-Path $Root 'Migration/Unreal'
$projectFile = Join-Path $projectDir 'FrontRoomsss.uproject'
if (!(Test-Path -LiteralPath $projectFile -PathType Leaf)) { throw "Missing Unreal project: $projectFile." }
if ($StationPaper -and !$ComposeOnly) { throw '-StationPaper requires -ComposeOnly.' }
if ($ComposeOnly -and $RepeatImport) { throw '-RepeatImport requires the import phase.' }
$accepted = Join-Path $projectDir 'Saved/RuntimeParity/current-unity-source.json'
if (!$UnitySource -and (Test-Path -LiteralPath $accepted -PathType Leaf)) {
    $UnitySource = (Get-Content -Raw -Encoding UTF8 -LiteralPath $accepted | ConvertFrom-Json).unitySource
    if (!$UnitySource) { throw 'The local source receipt has no Unity source revision.' }
}
if (!$UnitySource) { $UnitySource = 'HEAD' }
$pin = & git --no-optional-locks -C $source rev-parse --verify --end-of-options ($UnitySource + '^{commit}')
if ($LASTEXITCODE -ne 0 -or $pin -cnotmatch '^[0-9a-f]{40}$') { throw "Could not resolve Unity source: $UnitySource." }

$work = if ($OutputRoot) { [IO.Path]::GetFullPath($OutputRoot) }
    elseif ($StationPaper) { Join-Path $projectDir 'Saved/UnrealMigration/StationPaper' }
    else { Join-Path $projectDir 'Saved/UnrealMigration/StationPlan' }
if ($OutputRoot -and !$ComposeOnly) { throw '-OutputRoot requires -ComposeOnly.' }
$out = Join-Path $work 'Prints'
[void][IO.Directory]::CreateDirectory($out)
Add-Type -AssemblyName System.Drawing
Add-Type -ReferencedAssemblies 'System.Drawing' -TypeDefinition @'
using System;
using System.Drawing;
using System.Drawing.Imaging;
using System.Runtime.InteropServices;
using System.Security.Cryptography;

public sealed class StationPrint
{
    public readonly int Width;
    public readonly int Height;
    private readonly byte[] Pixels;

    public StationPrint(string path)
    {
        using (var bitmap = new Bitmap(path))
        {
            Width = bitmap.Width;
            Height = bitmap.Height;
            Pixels = new byte[checked(Width * Height * 3)];
            Transfer(bitmap, false);
        }
    }

    private void Transfer(Bitmap bitmap, bool write)
    {
        var data = bitmap.LockBits(new Rectangle(0, 0, Width, Height),
            write ? ImageLockMode.WriteOnly : ImageLockMode.ReadOnly, PixelFormat.Format24bppRgb);
        try
        {
            int pitch = Width * 3;
            for (int y = 0; y < Height; ++y)
            {
                IntPtr ptr = IntPtr.Add(data.Scan0, y * data.Stride);
                if (write) Marshal.Copy(Pixels, y * pitch, ptr, pitch);
                else Marshal.Copy(ptr, Pixels, y * pitch, pitch);
            }
        }
        finally { bitmap.UnlockBits(data); }
    }

    public void Overlay(StationPrint atlas, int sx, int sy, int w, int h, int dx, int dy)
    {
        if (sx < 0 || sy < 0 || dx < 0 || dy < 0 || w < 1 || h < 1 ||
            sx + w > atlas.Width || sy + h > atlas.Height || dx + w > Width || dy + h > Height)
            throw new ArgumentOutOfRangeException("w", "Patch rectangle exceeds its images.");
        int sourceTop = atlas.Height - sy - h;
        int targetTop = Height - dy - h;
        for (int y = 0; y < h; ++y)
            Buffer.BlockCopy(atlas.Pixels, ((sourceTop + y) * atlas.Width + sx) * 3,
                Pixels, ((targetTop + y) * Width + dx) * 3, w * 3);
    }

    public int ChangedFrom(StationPrint other)
    {
        if (other.Width != Width || other.Height != Height) throw new ArgumentException("Dimensions differ.");
        int changed = 0;
        for (int i = 0; i < Pixels.Length; i += 3)
            if (Pixels[i] != other.Pixels[i] || Pixels[i + 1] != other.Pixels[i + 1] || Pixels[i + 2] != other.Pixels[i + 2])
                ++changed;
        return changed;
    }

    public string Hash()
    {
        using (var sha = SHA256.Create())
            return BitConverter.ToString(sha.ComputeHash(Pixels)).Replace("-", "").ToLowerInvariant();
    }

    public void Save(string path)
    {
        using (var bitmap = new Bitmap(Width, Height, PixelFormat.Format24bppRgb))
        {
            Transfer(bitmap, true);
            bitmap.Save(path, ImageFormat.Png);
        }
    }
}
'@


$res = 'Assets/Resources'
$tx = 'Surfaces/Textures'
$names = @('Prop_EvacPlan_A_Room','Prop_EvacPlan_E_Room','Prop_EvacPlan_A_RoomPhase0','Prop_EvacPlan_E_RoomPhase0')
$locales = @('de','es','fr','ja','ko','pt-BR','ru','zh-Hans','zh-Hant')
$sourceLocales = $locales
$sheetHeight = 2048
if ($StationPaper) {
    $names = @('Prop_StationPaper_A')
    $locales = @('zh-Hans')
    $sheetHeight = 4096
}
$hashes = [ordered]@{}
$records = New-Object 'System.Collections.Generic.List[object]'

function Get-Sha256([string]$Path) {
    (Get-FileHash -LiteralPath $Path -Algorithm SHA256).Hash.ToLowerInvariant()
}

function Get-PinnedFile([string]$Relative) {
    $path = Join-Path $source $Relative
    if ($hashes.Contains($Relative)) { return $path }
    $expected = & git --no-optional-locks -C $source rev-parse --verify ($pin + ':' + $Relative)
    if ($LASTEXITCODE -ne 0) { throw "Missing pinned source: $Relative." }
    $actual = & git --no-optional-locks -C $source hash-object ('--path=' + $Relative) -- $path
    if ($LASTEXITCODE -ne 0 -or $actual -cne $expected) { throw "Source changed from $pin - $Relative." }
    $hashes[$Relative] = [ordered]@{ gitBlob = $expected; sha256 = Get-Sha256 $path }
    $path
}

function Publish-File([string]$Temporary, [string]$Destination) {
    if ([IO.File]::Exists($Destination)) { [IO.File]::Replace($Temporary, $Destination, [NullString]::Value) }
    else { [IO.File]::Move($Temporary, $Destination) }
}

function Write-Json([string]$Path, [object]$Data) {
    $temporary = $Path + '.tmp'
    $json = $Data | ConvertTo-Json -Depth 9
    [IO.File]::WriteAllText($temporary, ($json -replace '\r\n', [string][char]10) + [char]10,
        [Text.UTF8Encoding]::new($false))
    Publish-File $temporary $Path
}

function Build-Prints {
    $manifest = Get-Content -Raw -Encoding UTF8 -LiteralPath (Get-PinnedFile "$res/WorldText/manifest.json") | ConvertFrom-Json
    if ($manifest.version -ne 1 -or $manifest.languages.Count -ne $sourceLocales.Count) { throw 'Unexpected WorldText manifest.' }

    $paperSwaps = @()
    if ($StationPaper) {
        [void](Get-PinnedFile "$res/Surfaces/Prop_StationPaper.mat")
        [void](Get-PinnedFile "$res/$tx/Prop_StationPaper_Dates.json")
        $paperSwaps = @('de','es','fr','pt-BR')
        $paperPath = "$tx/Prop_StationPaper_A"
        foreach ($language in $manifest.languages) {
            if (($language.swap -ccontains $paperPath) -ne ($paperSwaps -ccontains $language.code) -or
                ($language.patch -ccontains $paperPath) -ne ($language.code -ceq 'zh-Hans')) {
                throw "Unexpected station paper ownership: $($language.code)."
            }
        }
        foreach ($code in $paperSwaps) {
            $relative = "$res/WorldText/$code/$paperPath.png"
            $asset = [StationPrint]::new((Get-PinnedFile $relative))
            $meta = Get-Content -Raw -LiteralPath (Get-PinnedFile ($relative + '.meta'))
            if ($asset.Width -ne 4096 -or $asset.Height -ne $sheetHeight -or
                $meta -cnotmatch '(?m)^\s+sRGBTexture: 1\r?$') { throw "Unexpected station paper size or gamma: $code." }
        }
    }

    $english = @{}
    foreach ($name in $names) {
        $english[$name] = [StationPrint]::new((Get-PinnedFile "$res/$tx/$name.png"))
        $meta = Get-Content -Raw -LiteralPath (Get-PinnedFile "$res/$tx/$name.png.meta")
        if ($english[$name].Width -ne 4096 -or $english[$name].Height -ne $sheetHeight -or
            $meta -cnotmatch '(?m)^\s+sRGBTexture: 1\r?$') { throw "Unexpected English size or gamma: $name." }
    }

    foreach ($code in $locales) {
        $language = $manifest.languages | Where-Object code -CEQ $code
        $folder = Join-Path $out $code
        [void][IO.Directory]::CreateDirectory($folder)
        foreach ($name in $names) {
            if ($language.patch -cnotcontains "$tx/$name") { throw "No authored localized patch: $code/$name." }
            $stem = "$res/WorldText/$code/$tx/$name~patch"
            $plan = Get-Content -Raw -Encoding UTF8 -LiteralPath (Get-PinnedFile "$stem.json") | ConvertFrom-Json
            if ($plan.width -ne 4096 -or $plan.height -ne $sheetHeight -or $plan.cell -ne 128 -or $plan.tail -ne 6 -or
                $plan.atlases -lt 1 -or $plan.atlases -gt 4 -or !$plan.rects -or $plan.rects.Count % 7 -ne 0) {
                throw "Unexpected rectangle descriptor: $stem.json."
            }

            $basePath = Get-PinnedFile "$res/$tx/$name.png"
            if ((Get-FileHash -LiteralPath $basePath -Algorithm SHA1).Hash -ine $plan.base_sha1) {
                throw "The patch names a different English source: $stem.json."
            }
            $art = [StationPrint]::new($basePath)
            $atlases = @(for ($index = 0; $index -lt $plan.atlases; ++$index) {
                [StationPrint]::new((Get-PinnedFile ($stem + $index + '.png')))
            })
            $cells = New-Object 'System.Collections.Generic.HashSet[string]'
            for ($index = 0; $index -lt $plan.rects.Count; $index += 7) {
                $r = @($plan.rects[$index..($index + 6)])
                if ($r[0] -lt 0 -or $r[0] -ge $atlases.Count -or
                    ($r[1..6] | Where-Object { $_ -lt 0 -or $_ % $plan.cell -ne 0 })) {
                    throw "Invalid rectangle offset: $stem.json."
                }
                for ($y = $r[6]; $y -lt ($r[6] + $r[4]); $y += $plan.cell) {
                    for ($x = $r[5]; $x -lt ($r[5] + $r[3]); $x += $plan.cell) {
                        if (!$cells.Add("$x,$y")) { throw "Overlapping patch cells: $stem.json." }
                    }
                }
                $art.Overlay($atlases[$r[0]], $r[1], $r[2], $r[3], $r[4], $r[5], $r[6])
            }
            $changed = $art.ChangedFrom($english[$name])
            if ($changed -le 0) { throw "Localized print is identical to English: $code/$name." }

            $png = Join-Path $folder "$name.png"
            $pixels = $art.Hash()
            if (!(Test-Path -LiteralPath $png -PathType Leaf) -or [StationPrint]::new($png).Hash() -cne $pixels) {
                $temporary = $png + '.tmp'
                $art.Save($temporary)
                if ([StationPrint]::new($temporary).Hash() -cne $pixels) { throw "PNG round-trip changed pixels: $code/$name." }
                Publish-File $temporary $png
            }

            $tailRelative = $stem + 'tail.png'
            $tail = Get-PinnedFile $tailRelative
            $tailArt = [StationPrint]::new($tail)
            if ($tailArt.Width -ne ($plan.width -shr $plan.tail) -or $tailArt.Height -ne ($plan.height -shr $plan.tail)) {
                throw "Invalid authored mip tail: $tailRelative."
            }
            $tailPath = Join-Path $folder "$name~mip6.png"
            $tailHash = $hashes[$tailRelative].sha256
            if (!(Test-Path -LiteralPath $tailPath -PathType Leaf) -or (Get-Sha256 $tailPath) -cne $tailHash) {
                Copy-Item -LiteralPath $tail -Destination ($tailPath + '.tmp') -Force
                Publish-File ($tailPath + '.tmp') $tailPath
            }

            $records.Add([ordered]@{
                locale = $code; sheet = $name; copies = ($plan.rects.Count / 7); changedPixels = $changed
                width = $art.Width; height = $art.Height; decodedBgrSha256 = $pixels; pngSha256 = Get-Sha256 $png
                print = "$code/$name.png"; originalMip6 = "$code/$name~mip6.png"; mip6Sha256 = $tailHash
            })
        }
    }
    $receipt = Join-Path $out 'receipt.json'
    $schema = if ($StationPaper) { 'frontrooms.unreal.station-paper' } else { 'frontrooms.unreal.station-prints' }
    $data = [ordered]@{ schema = $schema; version = 1; unitySourceCommit = $pin; pinnedInputs = $hashes; textures = $records }
    if ($StationPaper) {
        $data.fullSwaps = $paperSwaps
        $data.englishFallbacks = @('ja','ko','ru','zh-Hant')
    }
    Write-Json $receipt $data
    Write-Host "Station art source receipt: $receipt"
}

function Invoke-StationImport([string]$Editor, [int]$Attempt) {
    $script = Join-Path $PSScriptRoot 'import_unreal_station_prints.py'
    $log = Join-Path $work "import-$Attempt.log"
    $console = Join-Path $work "console-$Attempt.log"
    $process = [Diagnostics.Process]::new()
    $process.StartInfo.FileName = $Editor
    $process.StartInfo.WorkingDirectory = $projectDir
    $process.StartInfo.UseShellExecute = $false
    $process.StartInfo.CreateNoWindow = $true
    $process.StartInfo.RedirectStandardOutput = $true
    $process.StartInfo.RedirectStandardError = $true
    $process.StartInfo.EnvironmentVariables['FR_UNREAL_STATION_SOURCE'] = $pin
    $process.StartInfo.EnvironmentVariables['FR_UNREAL_STATION_ATTEMPT'] = [string]$Attempt
    $process.StartInfo.EnvironmentVariables['FR_UNREAL_STATION_RUN'] = $runId
    # FParse expects quotes following the equals sign for paths containing spaces.
    $process.StartInfo.Arguments = '"' + $projectFile +
        '" -run=pythonscript -script="' + $script +
        '" -nullrhi -unattended -nop4 -nosourcecontrol -nosplash -NoZenStore -stdout -UTF8Output -abslog="' + $log + '"'
    try {
        if (!$process.Start()) { throw 'Could not start the station print commandlet.' }
        $stdout = $process.StandardOutput.ReadToEndAsync()
        $stderr = $process.StandardError.ReadToEndAsync()
        $process.WaitForExit()
        [IO.File]::WriteAllText($console, $stdout.Result + [char]10 + $stderr.Result, [Text.UTF8Encoding]::new($false))
        if ($process.ExitCode -ne 0) { throw "Station print commandlet exited $($process.ExitCode). See $log and $console." }
    } finally { $process.Dispose() }

    $result = Get-Content -Raw -Encoding UTF8 -LiteralPath (Join-Path $work "import-$Attempt.json") | ConvertFrom-Json
    if ($result.status -cne 'passed' -or $result.unitySourceCommit -cne $pin -or
        $result.runId -cne $runId -or $result.packages.Count -ne 36) {
        throw "Station print result is incomplete. See $log."
    }
    $result
}

$runId = [Guid]::NewGuid().ToString('N')
$report = Join-Path $work 'report.json'
$lock = [IO.File]::Open((Join-Path $work 'pipeline.lock'), [IO.FileMode]::OpenOrCreate,
    [IO.FileAccess]::ReadWrite, [IO.FileShare]::None)
try {
    if (!$ComposeOnly) { Write-Json $report ([ordered]@{ status = 'running'; unitySourceCommit = $pin; runId = $runId }) }
    Build-Prints
    if ($ComposeOnly) { return }
    $engine = & (Join-Path $PSScriptRoot 'resolve_unreal_engine.ps1') -Root $Root -UnrealEditorCmd $UnrealEditorCmd
    $first = Invoke-StationImport $engine.EditorCmd 1
    $runs = @($first)
    if ($RepeatImport) {
        $second = Invoke-StationImport $engine.EditorCmd 2
        if ($second.written -ne 0 -or (Compare-Object $first.packages $second.packages -Property asset, sha256)) {
            throw 'Repeat import changed a station print package.'
        }
        $runs += $second
    }
    Write-Json $report ([ordered]@{
        status = 'passed'; unitySourceCommit = $pin; runId = $runId; engineVersion = $engine.Version; runs = $runs
    })
    Write-Host "Station evacuation art report: $report"
} catch {
    if (!$ComposeOnly) {
        Write-Json $report ([ordered]@{
            status = 'failed'; unitySourceCommit = $pin; runId = $runId; error = $_.Exception.Message
        })
    }
    throw
} finally { $lock.Dispose() }
