<#
.SYNOPSIS
Packages the prepared FrontRooms Unreal project as a Win64 Development release.
.DESCRIPTION
Verify the NativeAOT glass output against the project and source files before
building. Use -PreflightOnly to check those files without invoking Unreal.
A missing or stale output can be prepared separately with build_native_glass.ps1.
Use -BuildNativeGlass to let that script prepare it here, including its NuGet
restore when required. Other cooked content comes from the prepared project.
#>
[CmdletBinding()]
param(
    [string]$Root,
    [string]$UnrealEditorCmd,
    [string]$ReleaseDirectory,
    [switch]$PreflightOnly,
    [switch]$BuildNativeGlass
)

$ErrorActionPreference = 'Stop'
if (-not $Root) { $Root = Join-Path $PSScriptRoot '../..' }
$Root = (Resolve-Path -LiteralPath $Root).Path
$projectDirectory = Join-Path $Root 'Migration/Unreal'
$project = Join-Path $projectDirectory 'FrontRoomsss.uproject'
if (-not (Test-Path -LiteralPath $project -PathType Leaf)) { throw "Missing Unreal project: $project" }

$nativeSource = Join-Path $Root 'Migration/UnrealGlass'
$builder = Join-Path $nativeSource 'build_native_glass.ps1'
$nativeCache = Join-Path $projectDirectory 'Saved/GlassNative/win-x64'
$glassDll = Join-Path $nativeCache 'FrontRoomsGlassNative.dll'
$glassReceipt = Join-Path $nativeCache 'source-sha256.json'

function Get-Sha256 {
    param([string]$Path)
    (Get-FileHash -LiteralPath $Path -Algorithm SHA256).Hash.ToLowerInvariant()
}

function Test-GlassNative {
    if (-not (Test-Path -LiteralPath $glassDll -PathType Leaf)) { return "Missing $glassDll" }
    if (-not (Test-Path -LiteralPath $glassReceipt -PathType Leaf)) { return "Missing $glassReceipt" }
    try {
        $receipt = Get-Content -LiteralPath $glassReceipt -Raw -Encoding UTF8 | ConvertFrom-Json
    } catch {
        return "Invalid NativeAOT glass receipt: $glassReceipt"
    }
    if ($receipt.schema -cne 'frontrooms.unreal.glass-native-build' -or $receipt.abi -ne 1 -or
        $receipt.runtime -cne 'win-x64' -or $receipt.library -cne 'FrontRoomsGlassNative.dll' -or
        $receipt.librarySha256 -cne (Get-Sha256 $glassDll)) {
        return "NativeAOT glass output does not match its Win64 ABI 1 receipt: $glassReceipt"
    }

    $glassProject = Join-Path $nativeSource 'FrontRoomsGlassNative.csproj'
    [xml]$inputs = Get-Content -LiteralPath $glassProject -Raw -Encoding UTF8
    # The explicit Unity inputs plus the native wrapper and build files are the
    # same source set recorded by build_native_glass.ps1.
    $includes = @($inputs.Project.ItemGroup.Compile | Where-Object { $_.Include } | ForEach-Object { $_.Include })
    $includes += @('FractureMeshBuffer.cs', 'FrontRoomsGlassNative.cs', 'FrontRoomsGlassNative.csproj', 'build_native_glass.ps1')
    if (@($receipt.sources).Count -ne $includes.Count) {
        return 'NativeAOT glass receipt does not cover the current source set.'
    }
    foreach ($include in $includes) {
        $file = [IO.Path]::GetFullPath((Join-Path $nativeSource $include))
        $relativePath = $file.Substring($Root.Length + 1).Replace('\', '/')
        if (-not (Test-Path -LiteralPath $file -PathType Leaf)) { return "Missing NativeAOT glass input: $file" }
        $entry = @($receipt.sources | Where-Object { $_.path -ceq $relativePath })
        if ($entry.Count -ne 1 -or $entry[0].sha256 -cne (Get-Sha256 $file)) {
            return "NativeAOT glass receipt differs from the current source: $relativePath"
        }
    }
    return $null
}

$glassProblem = Test-GlassNative
if ($glassProblem -and $BuildNativeGlass) {
    Write-Host $glassProblem
    & $builder
    $glassProblem = Test-GlassNative
}
if ($glassProblem) {
    throw "$glassProblem. Run '$builder' to prepare it, or pass -BuildNativeGlass to allow that restore."
}
$glassHash = Get-Sha256 $glassDll
$receiptHash = Get-Sha256 $glassReceipt
Write-Host "Verified Win64 GlassNative ABI 1 DLL SHA-256 $glassHash"
if ($PreflightOnly) { return }

if (-not $ReleaseDirectory) {
    $run = (Get-Date -Format 'yyyyMMdd-HHmmss') + '-' + [Guid]::NewGuid().ToString('N').Substring(0, 8)
    $ReleaseDirectory = Join-Path $projectDirectory ('Saved/WindowsRelease/' + $run)
}
$release = [IO.Path]::GetFullPath($ExecutionContext.SessionState.Path.GetUnresolvedProviderPathFromPSPath($ReleaseDirectory))
$archive = Join-Path $release 'archive'
$stage = Join-Path $release 'stage'
if ((Test-Path -LiteralPath $archive) -or (Test-Path -LiteralPath $stage)) {
    throw "Choose a new release directory. This destination already contains an archive or staging output: $release"
}
$engine = & (Join-Path $PSScriptRoot 'resolve_unreal_engine.ps1') -Root $Root -UnrealEditorCmd $UnrealEditorCmd
$uat = Join-Path (Split-Path -Parent $engine.BuildScript) 'RunUAT.bat'
if (-not (Test-Path -LiteralPath $uat -PathType Leaf)) { throw "Missing Unreal AutomationTool launcher: $uat" }

# The editor or Game makefile can predate the optional RuntimeDependencies output.
# Gather again so the checked DLL and receipt are included after the first publish.
& $engine.BuildScript FrontRooms Win64 Development "-Project=$project" -WaitMutex -NoHotReloadFromIDE -gather
if ($LASTEXITCODE -ne 0) { throw "Unreal Win64 build exited $LASTEXITCODE." }

$uatArguments = @('BuildCookRun', "-project=$project", '-target=FrontRooms', '-platform=Win64',
    '-clientconfig=Development', '-skipbuild', '-cook', '-stage', '-pak', '-iostore', '-archive',
    "-archivedirectory=$archive", "-stagingdirectory=$stage", '-unattended', '-nop4', '-utf8output',
    '-NoCompileEditor', '-AdditionalCookerOptions=-NoZenStore')
& $uat @uatArguments
if ($LASTEXITCODE -ne 0) { throw "Unreal BuildCookRun exited $LASTEXITCODE." }

$windowsArchive = Join-Path $archive 'Windows'
if (-not (Test-Path -LiteralPath (Join-Path $windowsArchive 'FrontRooms.exe') -PathType Leaf) -and
    (Test-Path -LiteralPath (Join-Path $archive 'FrontRooms.exe') -PathType Leaf)) {
    $windowsArchive = $archive
}
$launcher = Join-Path $windowsArchive 'FrontRooms.exe'
$packageBin = Join-Path $windowsArchive 'FrontRoomsss/Binaries/Win64'
$innerExe = Join-Path $packageBin 'FrontRooms.exe'
$packageGlassDll = Join-Path $packageBin 'FrontRoomsGlassNative.dll'
$packageGlassReceipt = Join-Path $packageBin 'FrontRoomsGlassNative.sources.json'
foreach ($file in @($launcher, $innerExe, $packageGlassDll, $packageGlassReceipt)) {
    if (-not (Test-Path -LiteralPath $file -PathType Leaf)) { throw "Required Win64 archive output is missing: $file" }
}
if ((Get-Sha256 $packageGlassDll) -cne $glassHash -or (Get-Sha256 $packageGlassReceipt) -cne $receiptHash) {
    throw 'The staged NativeAOT glass library or build receipt differs from the verified input.'
}
Write-Output $launcher
