<#
.SYNOPSIS
Records the rendering pipelines the Win64 game needs, so that the next release has them ready before play.
.DESCRIPTION
Unreal prepares most pipelines from the materials by itself. Those it cannot foresee are made at first use, and
the picture stops for it. This script plays a Development release at every quality level, with and without ray
tracing, and turns what the engine recorded into one file under Migration/Unreal/Build/Windows/PipelineCaches.
The next cook builds the pipeline cache of the release from that file. The title waits until the cache is loaded.

Record after the last change to shaders, materials or lighting: a shader that changes afterwards drops out of the
cache. The release has to come from the project as it is now, because the shader keys that its cook leaves in
Saved/Cooked translate the recordings.

    package_unreal_win64.ps1 -ReleaseDirectory <folder>
    record_unreal_pipelines.ps1 -ReleaseDirectory <folder>
    package_unreal_win64.ps1

A play takes two to three minutes. The first thirteen follow the route of FrontRooms.StreamingRoute: title, start,
rooms, both ways down, caught and retry. The others break a door and a window and let the Relay hunt.
.PARAMETER Levels
QUALITY levels to play, 0 LOW to 3 ULTRA. An empty list plays the release as it starts by itself.
.PARAMETER ConvertOnly
Takes the recordings of an earlier run (its folder under Saved/PipelineRecording) instead of playing again.
#>
[CmdletBinding()]
param(
    [Parameter(Mandatory)][string]$ReleaseDirectory,
    [string]$Root,
    [string]$UnrealEditorCmd,
    [int[]]$Levels = @(0, 1, 2, 3),
    [string]$ConvertOnly,
    [int]$MinutesPerPlay = 10
)

$ErrorActionPreference = 'Stop'
if (-not $Root) { $Root = Join-Path $PSScriptRoot '../..' }
$Root = (Resolve-Path -LiteralPath $Root).Path
$projectDirectory = Join-Path $Root 'Migration/Unreal'
$project = Join-Path $projectDirectory 'FrontRoomsss.uproject'
$engine = & (Join-Path $PSScriptRoot 'resolve_unreal_engine.ps1') -Root $Root -UnrealEditorCmd $UnrealEditorCmd

$release = (Resolve-Path -LiteralPath $ReleaseDirectory).Path
$game = @('archive/Windows', 'archive', '.') | ForEach-Object { Join-Path $release "$_/FrontRoomsss/Binaries/Win64/FrontRooms.exe" } |
    Where-Object { Test-Path -LiteralPath $_ -PathType Leaf } | Select-Object -First 1
if (-not $game) { throw "No Development release of FrontRooms in $release" }

$keys = Join-Path $projectDirectory 'Saved/Cooked/Windows/FrontRoomsss/Metadata/PipelineCaches'
$keyFiles = @(Get-ChildItem -LiteralPath $keys -Filter '*.shk' -ErrorAction SilentlyContinue)
if (-not $keyFiles) {
    throw "The cook left no shader keys in $keys. DefaultEngine.ini has to say NeedsShaderStableKeys=True under [DevOptions.Shaders]."
}

$map = '/Game/FrontRooms/UnityMapped/Level0_CampaignPreview'
$plays = @()
if ($Levels) {
    foreach ($level in $Levels) {
        $plays += @{ Name = "level$level-traced"; Map = "${map}?Seed=20656951"; Commands = "FrontRooms.Graphics.Level $level 1,FrontRooms.StreamingRoute" }
        $plays += @{ Name = "level$level-painted"; Map = "${map}?Seed=20656951"; Commands = "FrontRooms.Graphics.Level $level 0,FrontRooms.StreamingRoute" }
        $plays += @{ Name = "level$level-no-ray-tracing"; Map = "${map}?Seed=20656951"; Commands = "FrontRooms.Graphics.Level $level 0,FrontRooms.StreamingRoute"; Extra = '-noraytracing' }
    }
}
$plays += @{ Name = 'own-level'; Map = "${map}?Seed=20656951"; Commands = 'FrontRooms.StreamingRoute' }
foreach ($light in @(@('traced', ''), @('no-ray-tracing', '-noraytracing'))) {
    $plays += @{ Name = "door-$($light[0])"; Map = "${map}?Seed=20656951?Retry"; Test = 'FrontRooms.Doors.Play.LeafLod'; Extra = $light[1] }
    $plays += @{ Name = "relay-$($light[0])"; Map = "${map}?Seed=20656951?Retry"; Test = 'FrontRooms.Relay.BodyBrace.Play'; Extra = $light[1] }
    $plays += @{ Name = "window-$($light[0])"; Map = "${map}?Seed=20656951"; Test = 'FrontRooms.Windows.GlassShot.Play'; Extra = $light[1] }
}

if ($ConvertOnly) { $recordings = (Resolve-Path -LiteralPath $ConvertOnly).Path }
else {
    $recordings = Join-Path $projectDirectory ('Saved/PipelineRecording/' + (Get-Date -Format 'yyyyMMdd-HHmmss'))
    $failed = @()
    foreach ($play in $plays) {
        $box = Join-Path $recordings $play.Name
        New-Item -ItemType Directory -Force -Path $box | Out-Null
        # A test ends the game in the ordinary way, which saves the recording. The route saves it by itself.
        $commands = if ($play.Test) { "Automation RunTests $($play.Test);SoftQuit" } else { $play.Commands }
        $arguments = @($play.Map, '-game -d3d12 -RenderOffscreen -windowed -ForceRes -ResX=1920 -ResY=1080 -unattended -nosplash -nosound -logpso',
            "`"-UserDir=$box`"", "`"-abslog=$box/game.log`"", "`"-FrontRoomsRouteOut=$box`"",
            $play.Extra, "-ExecCmds=`"DisableAllScreenMessages,$commands`"") | Where-Object { $_ }
        $clock = [Diagnostics.Stopwatch]::StartNew()
        $process = Start-Process -FilePath $game -ArgumentList ($arguments -join ' ') -PassThru
        $ended = $process.WaitForExit($MinutesPerPlay * 60000)
        if (-not $ended) { $process.Kill(); $process.WaitForExit() }

        $log = Join-Path $box 'game.log'
        $recorded = @(Get-ChildItem -LiteralPath $box -Recurse -Filter '*.rec.upipelinecache')
        $problem = if (-not $ended) { "stopped after $MinutesPerPlay minutes" }
            elseif (-not $recorded) { 'recorded nothing' }
            elseif (Select-String -LiteralPath $log -Pattern 'Command not recognized: FrontRooms' -Quiet) { 'the release does not know one of its commands' }
            elseif ($play.Test -and -not (Select-String -LiteralPath $log -Pattern 'Test Completed\. Result=\{Success\}' -Quiet)) { "$($play.Test) did not pass" }
            elseif (-not $play.Test -and -not (Select-String -LiteralPath (Join-Path $box 'summary.txt') -Pattern '^result: ok' -Quiet -ErrorAction SilentlyContinue)) { 'the route was not finished' }
        Write-Host ('{0,-24} {1,4:N0} s  {2,8:N0} KB  {3}' -f $play.Name, $clock.Elapsed.TotalSeconds,
            (($recorded | Measure-Object -Property Length -Sum).Sum / 1KB), $(if ($problem) { $problem } else { 'ok' }))
        if ($problem) { $failed += $play.Name }
    }
    if ($failed) { throw "These plays are incomplete: $($failed -join ', '). Look at their game.log under $recordings, then use -ConvertOnly or record again." }
}

# The cook looks for *<shader library>_<shader format>.spc in this folder and fails on a file that it cannot read.
$target = Join-Path $projectDirectory 'Build/Windows/PipelineCaches/Recorded_FrontRoomsss_PCD3D_SM6.spc'
$fresh = Join-Path $recordings 'Recorded_FrontRoomsss_PCD3D_SM6.spc'
$log = Join-Path $recordings 'convert.log'
& $engine.EditorCmd $project -run=ShaderPipelineCacheTools Expand "$recordings/*.rec.upipelinecache" "$keys/*PCD3D_SM6.shk" $fresh `
    -unattended -nop4 -nosplash -NoZenStore "-abslog=$log" | Out-Null
if ($LASTEXITCODE -ne 0 -or -not (Test-Path -LiteralPath $fresh -PathType Leaf)) { throw "The recordings could not be converted. See $log" }
Select-String -LiteralPath $log -Pattern 'LogShaderPipelineCacheTools: Display: (Loaded \d+ PSOs total|Generated \d+ stable PSOs).*' |
    ForEach-Object { Write-Host $_.Matches[0].Value.Replace('LogShaderPipelineCacheTools: Display: ', '') }
New-Item -ItemType Directory -Force -Path (Split-Path -Parent $target) | Out-Null
Move-Item -LiteralPath $fresh -Destination $target -Force
Write-Host 'Package again to put the recorded pipelines into the release.'
Write-Output $target
