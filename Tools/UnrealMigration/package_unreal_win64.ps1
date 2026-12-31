<#
.SYNOPSIS
Packages the prepared FrontRooms Unreal project for Windows, for tests or for players.
.DESCRIPTION
Builds, cooks and archives the game. The cooked content comes from the prepared project.

-Configuration Development, the default, is for tests. It holds every map, the console, the log and the debug files.
-Configuration Shipping is what players get: the campaign map alone, without debug text over the picture and without
the files that only a developer can use. Its symbols stay next to the archive, to read crash reports with.
#>
[CmdletBinding()]
param(
    [string]$Root,
    [string]$UnrealEditorCmd,
    [string]$ReleaseDirectory,
    [ValidateSet('Development', 'Shipping')][string]$Configuration = 'Development'
)

$ErrorActionPreference = 'Stop'
if (-not $Root) { $Root = Join-Path $PSScriptRoot '../..' }
$Root = (Resolve-Path -LiteralPath $Root).Path
$projectDirectory = Join-Path $Root 'Migration/Unreal'
$project = Join-Path $projectDirectory 'FrontRoomsss.uproject'
if (-not (Test-Path -LiteralPath $project -PathType Leaf)) { throw "Missing Unreal project: $project" }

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

# The editor or Game makefile can predate an optional RuntimeDependencies output: gather again.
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
foreach ($file in @($launcher, $innerExe)) {
    if (-not (Test-Path -LiteralPath $file -PathType Leaf)) { throw "Required Win64 archive output is missing: $file" }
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
