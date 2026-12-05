[CmdletBinding(DefaultParameterSetName = "Capture")]
param(
    [string]$Root,
    [Parameter(ParameterSetName = "Capture")]
    [string]$UnityEditor,
    [Parameter(ParameterSetName = "Capture")]
    [int]$Seed = 2554,
    [Parameter(ParameterSetName = "Capture")]
    [switch]$CaptureOnly,
    [Parameter(Mandatory = $true, ParameterSetName = "Import")]
    [string]$InputSnapshot,
    [string]$Bindings,
    [string]$AssetBatchReport,
    [string]$OutputLevel,
    [string]$UnrealEditorCmd,
    [ValidateRange(60, 7200)]
    [int]$TimeoutSeconds = 1800
)

$ErrorActionPreference = "Stop"
if (-not $Root) { $Root = Join-Path $PSScriptRoot "../.." }
$Root = (Resolve-Path -LiteralPath $Root).Path
$project = Join-Path $Root "Migration/Unreal/FrontRoomsss.uproject"
$runId = [Guid]::NewGuid().ToString("N")
$run = Join-Path $Root "Migration/Unreal/Saved/SceneSnapshots/$runId"
New-Item -ItemType Directory -Path $run -Force | Out-Null
$revision = git -C $Root rev-parse HEAD
if ($LASTEXITCODE -ne 0 -or $revision -notmatch '^[0-9a-f]{40}$') { throw "Could not identify the Unity revision." }
$projectVersion = Get-Content -LiteralPath (Join-Path $Root "ProjectSettings/ProjectVersion.txt") -Raw
if ($projectVersion -notmatch '(?m)^m_EditorVersion: (\S+)') { throw "ProjectVersion.txt does not specify a Unity version." }
$version = $Matches[1]

function Invoke-EditorStage {
    param([string]$Name, [string]$Executable, [string[]]$Arguments)
    $tokens = foreach ($argument in $Arguments) {
        if ($argument.Contains('"')) { throw "Unexpected quote in editor argument." }
        if ($argument -notmatch '\s') { $argument }
        elseif ($argument -match '^(-[^=\s]+=)(.+)$') { $Matches[1] + '"' + $Matches[2] + '"' }
        else { '"' + $argument + '"' }
    }
    $launch = @{
        FilePath = $Executable
        ArgumentList = ($tokens -join " ")
        WorkingDirectory = $Root
        WindowStyle = "Hidden"
        PassThru = $true
    }
    Write-Host "FrontRooms scene: $Name"
    $process = Start-Process @launch
    try {
        if (-not $process.WaitForExit($TimeoutSeconds * 1000)) {
            $process.Kill()
            $process.WaitForExit()
            throw "$Name timed out. See $run."
        }
        if ($process.ExitCode -ne 0) { throw "$Name exited $($process.ExitCode). See $run." }
    } finally {
        $process.Dispose()
    }
}

if ($PSCmdlet.ParameterSetName -eq "Capture") {
    git -C $Root diff --quiet HEAD -- Assets ProjectSettings Packages
    if ($LASTEXITCODE -ne 0) { throw "The committed Unity input has working-tree changes. Capture a clean source revision." }
    if (-not $UnityEditor) {
        $hubRoots = @((Join-Path $env:ProgramFiles "Unity/Hub/Editor"))
        $hubLocation = Join-Path $env:APPDATA "UnityHub/secondaryInstallPath.json"
        if (Test-Path -LiteralPath $hubLocation -PathType Leaf) {
            $configured = Get-Content -LiteralPath $hubLocation -Raw | ConvertFrom-Json
            if ($configured -is [string] -and $configured) { $hubRoots += $configured }
        }
        $candidates = $hubRoots | ForEach-Object { Join-Path $_ "$version/Editor/Unity.exe" }
        $UnityEditor = $candidates | Where-Object { Test-Path -LiteralPath $_ -PathType Leaf } | Select-Object -First 1
    }
    if (-not $UnityEditor) { throw "Install Unity $version or pass -UnityEditor with its Editor executable." }
    $UnityEditor = (Resolve-Path -LiteralPath $UnityEditor).Path
    $snapshot = Join-Path $run "snapshot.json"
    $unityLog = Join-Path $run "unity-capture.log"
    # The production autopilot replaces PNGs in its default directory.
    # Preserve that directory and keep this capture's evidence beside its log.
    $verification = Join-Path $Root "Verification/main-autopilot"
    $originalVerification = Join-Path $run "autopilot-original"
    $capturedVerification = Join-Path $run "autopilot-output"
    foreach ($candidate in @((Split-Path -Parent $verification), $verification, $run)) {
        if (Test-Path -LiteralPath $candidate) {
            $entry = Get-Item -LiteralPath $candidate -Force
            if (-not $entry.FullName.StartsWith($Root + "\", [StringComparison]::OrdinalIgnoreCase) -or
                ($entry.Attributes -band [IO.FileAttributes]::ReparsePoint)) {
                throw "Scene capture output must remain inside the mapping worktree."
            }
        }
    }
    if (Test-Path -LiteralPath $verification -PathType Container) {
        Move-Item -LiteralPath $verification -Destination $originalVerification
    }
    try {
        Invoke-EditorStage "Unity capture" $UnityEditor @(
            "-batchmode", "-projectPath", $Root, "-logFile", $unityLog,
            "-executeMethod", "FrontRoomsUnrealSceneExporter.ExportInitialMapCommandLine",
            "-frontRoomsSceneSourceCommit", $revision, "-frontRoomsSceneSeed", "$Seed",
            "-frontRoomsSceneOutput", $snapshot
        )
    } finally {
        if (Test-Path -LiteralPath $verification -PathType Container) {
            Move-Item -LiteralPath $verification -Destination $capturedVerification
        }
        if (Test-Path -LiteralPath $originalVerification -PathType Container) {
            Move-Item -LiteralPath $originalVerification -Destination $verification
        }
    }
} else {
    $snapshot = (Resolve-Path -LiteralPath $InputSnapshot).Path
}

$manifest = Get-Content -LiteralPath $snapshot -Raw -Encoding UTF8 | ConvertFrom-Json
if ($manifest.schema -ne "frontrooms.unreal.scene-snapshot" -or $manifest.schemaVersion -ne 1 -or
    $manifest.sourceCommit -cne $revision -or $manifest.unityVersion -cne $version -or @($manifest.nodes).Count -eq 0) {
    throw "The scene snapshot does not match this Unity revision, version or schema. See $snapshot."
}
Write-Host "FrontRooms Unity scene snapshot: $snapshot"
if ($CaptureOnly) { return }

$engine = & (Join-Path $PSScriptRoot "resolve_unreal_engine.ps1") -Root $Root -UnrealEditorCmd $UnrealEditorCmd
if ($engine.Version -ne "5.8.4") { throw "This mapping run requires Unreal 5.8.4." }
if (-not $OutputLevel) {
    $mapName = "Seed_$($manifest.seed)_$($runId.Substring(0, 8))".Replace("-", "N")
    $OutputLevel = "/Game/FrontRooms/UnityMapped/$mapName"
}
$report = Join-Path $run "report.json"
$unrealLog = Join-Path $run "unreal-scene.log"
$arguments = @($project, "-run=FrontRoomsScene", "-Snapshot=$snapshot", "-OutputLevel=$OutputLevel", "-Report=$report",
    "-abslog=$unrealLog", "-unattended", "-nosplash", "-nullrhi", "-NoZenStore", "-nop4")
if ($AssetBatchReport) {
    $batchPath = (Resolve-Path -LiteralPath $AssetBatchReport).Path
    $batch = Get-Content -LiteralPath $batchPath -Raw -Encoding UTF8 | ConvertFrom-Json
    if ($batch.sourceCommit -cne $revision -or $batch.engineVersion -ne $engine.Version -or
        $batch.status -notin @("imported", "passed", "completed-with-deferred")) {
        throw "Choose a completed asset batch for this Unity revision and UE version."
    }
    $bridge = Join-Path (Split-Path -Parent $batchPath) "asset_bridge.json"
    if (-not (Test-Path -LiteralPath $bridge -PathType Leaf)) { throw "Asset bridge is missing beside $batchPath." }
    $arguments += "-AssetBridge=$bridge"
}
if ($Bindings) { $arguments += "-Bindings=$((Resolve-Path -LiteralPath $Bindings).Path)" }
try {
    Invoke-EditorStage "Unreal scene import" $engine.EditorCmd $arguments
} finally {
    if (Test-Path -LiteralPath $report) { Write-Host "FrontRooms Unreal scene report: $report" }
}
