<#
.SYNOPSIS
Packages the prepared FrontRooms Unreal project for Windows, for tests or for players.
.DESCRIPTION
-Configuration Development, the default, is for tests. It holds every map, the console, the log and the debug files.
-Configuration Shipping is what players get: the campaign map alone, without debug text over the picture and without
the files that only a developer can use. Its symbols stay next to the archive, to read crash reports with.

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
    [ValidateSet('Development', 'Shipping')][string]$Configuration = 'Development',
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
& $engine.BuildScript FrontRooms Win64 $Configuration "-Project=$project" -WaitMutex -NoHotReloadFromIDE -gather
if ($LASTEXITCODE -ne 0) { throw "Unreal Win64 build exited $LASTEXITCODE." }

$uatArguments = @('BuildCookRun', "-project=$project", '-target=FrontRooms', '-platform=Win64',
    "-clientconfig=$Configuration", '-skipbuild', '-cook', '-stage', '-pak', '-iostore', '-archive',
    "-archivedirectory=$archive", "-stagingdirectory=$stage", '-unattended', '-nop4', '-utf8output',
    '-NoCompileEditor', '-AdditionalCookerOptions=-NoZenStore')
$campaignMap = '/Game/FrontRooms/UnityMapped/Level0_CampaignPreview'
if ($Configuration -eq 'Shipping') {
    # A map named here takes the place of the project's list, whose other maps are gallery stops for developers.
    # A computer without the Visual C++ runtime installs it at the first start.
    $uatArguments += "-MapsToCook=$campaignMap", '-nodebuginfo', '-prereqs'
}
& $uat @uatArguments
if ($LASTEXITCODE -ne 0) { throw "Unreal BuildCookRun exited $LASTEXITCODE." }

$windowsArchive = Join-Path $archive 'Windows'
if (-not (Test-Path -LiteralPath (Join-Path $windowsArchive 'FrontRooms.exe') -PathType Leaf) -and
    (Test-Path -LiteralPath (Join-Path $archive 'FrontRooms.exe') -PathType Leaf)) {
    $windowsArchive = $archive
}
$launcher = Join-Path $windowsArchive 'FrontRooms.exe'
$packageBin = Join-Path $windowsArchive 'FrontRoomsss/Binaries/Win64'
$innerName = if ($Configuration -eq 'Shipping') { 'FrontRooms-Win64-Shipping' } else { 'FrontRooms' }
$innerExe = Join-Path $packageBin "$innerName.exe"
$packageGlassDll = Join-Path $packageBin 'FrontRoomsGlassNative.dll'
$packageGlassReceipt = Join-Path $packageBin 'FrontRoomsGlassNative.sources.json'
foreach ($file in @($launcher, $innerExe, $packageGlassDll, $packageGlassReceipt)) {
    if (-not (Test-Path -LiteralPath $file -PathType Leaf)) { throw "Required Win64 archive output is missing: $file" }
}
if ((Get-Sha256 $packageGlassDll) -cne $glassHash -or (Get-Sha256 $packageGlassReceipt) -cne $receiptHash) {
    throw 'The staged NativeAOT glass library or build receipt differs from the verified input.'
}

if ($Configuration -eq 'Shipping') {
    $contentList = Join-Path $windowsArchive 'Manifest_UFSFiles_Win64.txt'
    if (-not (Test-Path -LiteralPath $contentList -PathType Leaf)) { throw "Missing the list of packaged content: $contentList" }
    $maps = @(Get-Content -LiteralPath $contentList -Encoding UTF8 | ForEach-Object { ($_ -split "`t")[0] } |
        Where-Object { $_ -like 'FrontRoomsss/*.umap' })
    if ($maps.Count -ne 1 -or $maps[0] -cne ($campaignMap.Replace('/Game/', 'FrontRoomsss/Content/') + '.umap')) {
        throw "A package for players holds the campaign map alone. This one has: $($maps -join ', ')"
    }

    $symbols = Join-Path $projectDirectory "Binaries/Win64/$innerName.pdb"
    if (Test-Path -LiteralPath $symbols -PathType Leaf) {
        Copy-Item -LiteralPath $symbols -Destination (New-Item -ItemType Directory -Force -Path (Join-Path $release 'symbols')).FullName
    }
    # The engine stages its graphics debug layers and its file lists with every configuration. The game never loads them.
    $files = @(Get-ChildItem -LiteralPath $windowsArchive -Recurse -File)
    $files | Where-Object { $_.Name -like 'VkLayer_*' -or $_.Name -eq 'd3d12SDKLayers.dll' -or $_.Name -like 'Manifest_*_Win64.txt' } |
        Remove-Item
    # These come back with an engine plugin or a changed build, so they stop the release instead of being cut out of it.
    $foreign = @($files | Where-Object { $_.Extension -eq '.pdb' -or $_.Name -in 'onnxruntime.dll', 'DirectML.dll' })
    if ($foreign) { throw "These files do not belong in a package for players: $($foreign.FullName -join ', ')" }
    $size = (Get-ChildItem -LiteralPath $windowsArchive -Recurse -File | Measure-Object -Property Length -Sum).Sum
    Write-Host ('Win64 Shipping package: {0:N0} MB' -f ($size / 1MB))
}
Write-Output $launcher
