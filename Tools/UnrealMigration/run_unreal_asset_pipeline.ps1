[CmdletBinding()]
param(
    [string]$Root,
    [string]$UnrealEditorCmd,
    [switch]$PlanOnly,
    [switch]$ImportOnly,
    [string]$FinalizeFrom,
    [string]$UnitySource,
    [string]$WindowFoilCapture
)

$ErrorActionPreference = "Stop"
if (($PlanOnly -and $ImportOnly) -or ($FinalizeFrom -and ($PlanOnly -or $ImportOnly))) {
    throw "Choose one of -PlanOnly, -ImportOnly or -FinalizeFrom."
}
if (-not $Root) { $Root = Join-Path $PSScriptRoot "../.." }
$Root = (Resolve-Path -LiteralPath $Root).Path
$projectRoot = Join-Path $Root "Migration/Unreal"
$project = Join-Path $projectRoot "FrontRoomsss.uproject"
$content = Join-Path $projectRoot "Content"
if (-not (Test-Path -LiteralPath $project -PathType Leaf)) { throw "Missing Unreal project: $project" }
$node = (Get-Command -Name node -CommandType Application -ErrorAction Stop | Select-Object -First 1).Source
$savedRoot = Join-Path $projectRoot "Saved/UnityAssetPipeline"
$runDirectory = Join-Path $savedRoot ([Guid]::NewGuid().ToString("N"))
New-Item -ItemType Directory -Path $runDirectory -Force | Out-Null
$reportPath = Join-Path $runDirectory "report.json"
$report = [ordered]@{
    schema = "frontrooms.unreal.bulk-import-result"
    schemaVersion = 1
    status = "running"
    sourceCommit = $null
    engineVersion = $null
    stages = @()
    counts = $null
    visualImport = $null
    deferred = @()
    missingPackages = @()
    error = $null
}

function Save-Report {
    $json = $report | ConvertTo-Json -Depth 9
    [IO.File]::WriteAllText($reportPath, $json + [char]10, [Text.UTF8Encoding]::new($false))
}

function ConvertTo-NativeArgument {
    param([string]$Value)
    $prefix = ""
    # Unreal's FParse::Value requires quotes to begin after the equals sign.
    if ($Value -cmatch '^(-[^=\s]+=)(.*)$') {
        $prefix = $Matches[1]
        $Value = $Matches[2]
    }
    if ($Value.Length -gt 0 -and $Value -notmatch '[\s"]') { return $prefix + $Value }
    $escaped = [regex]::Replace([regex]::Replace($Value, '(\\*)"', '$1$1\"'), '(\\+)$', '$1$1')
    return $prefix + '"' + $escaped + '"'
}

function Invoke-BatchStage {
    param([string]$Name, [string]$Executable, [string[]]$ProcessArguments)
    $logName = "$Name.log"
    $logPath = Join-Path $runDirectory $logName
    $stage = [ordered]@{ name = $Name; status = "running"; log = $logName; exitCode = $null }
    $report.stages += $stage
    Save-Report
    Write-Host "Unreal Unity assets: $Name"
    $process = [Diagnostics.Process]::new()
    $process.StartInfo.FileName = $Executable
    $process.StartInfo.Arguments = (($ProcessArguments | ForEach-Object { ConvertTo-NativeArgument $_ }) -join " ")
    $process.StartInfo.WorkingDirectory = $Root
    $process.StartInfo.UseShellExecute = $false
    $process.StartInfo.CreateNoWindow = $true
    $process.StartInfo.RedirectStandardOutput = $true
    $process.StartInfo.RedirectStandardError = $true
    try {
        if (-not $process.Start()) { throw "Could not start $Name" }
        $stdout = $process.StandardOutput.ReadToEndAsync()
        $stderr = $process.StandardError.ReadToEndAsync()
        $process.WaitForExit()
        [IO.File]::WriteAllText($logPath, $stdout.Result + [char]10 + $stderr.Result, [Text.UTF8Encoding]::new($false))
        $stage.exitCode = $process.ExitCode
        if ($stage.exitCode -ne 0) { throw "$Name exited $($stage.exitCode). See $logPath" }
        $stage.status = "passed"
    } catch {
        $stage.status = "failed"
        throw
    } finally {
        $process.Dispose()
        Save-Report
    }
}

$lock = $null
try {
    $sourceReceipt = Join-Path $projectRoot 'Saved/RuntimeParity/current-unity-source.json'
    if (!$UnitySource -and (Test-Path -LiteralPath $sourceReceipt -PathType Leaf) -and
        (git -C $Root branch --show-current) -eq 'unreal-mapping') {
        $UnitySource = (Get-Content -LiteralPath $sourceReceipt -Raw -Encoding UTF8 | ConvertFrom-Json).unitySource
        if (!$UnitySource) { throw "The Windows Unity source receipt has no revision." }
    }
    if ($UnitySource) {
        $report.sourceCommit = git -C $Root rev-parse --verify --end-of-options ($UnitySource + '^{commit}')
        if ($LASTEXITCODE -ne 0) { throw "Could not resolve the integrated Unity source revision." }

        # The material exporter also looks up .meta GUIDs outside Resources.
        # Verify actual files against the source while keeping the mapping-only
        # Unity editor tools and their assembly bridge in the worktree.
        $changed = @(git -C $Root -c core.quotePath=false diff --no-renames --name-only $report.sourceCommit -- Assets AudioSource)
        if ($LASTEXITCODE -ne 0) { throw "Could not list the Unity source differences." }
        $untracked = @(git -C $Root -c core.quotePath=false ls-files --others --exclude-standard -- Assets AudioSource)
        if ($LASTEXITCODE -ne 0) { throw "Could not list the Unity source files outside the index." }
        foreach ($relative in ($changed + $untracked | Sort-Object -Unique)) {
            if ($relative -match '^Assets/Editor/UnrealMigration(?:/|\.meta$)' -or
                $relative -match '^Assets/Scripts/FrontRoomsEditorAssemblyAccess\.cs(?:\.meta)?$') { continue }
            $expected = git -C $Root rev-parse --verify --quiet ($report.sourceCommit + ':' + $relative)
            if ($LASTEXITCODE -ne 0) { $expected = $null }
            $path = Join-Path $Root $relative
            $actual = $null
            if (Test-Path -LiteralPath $path -PathType Leaf) {
                $actual = git -C $Root hash-object ('--path=' + $relative) -- $path
                if ($LASTEXITCODE -ne 0) { throw "Could not read the Unity source file: $relative" }
            }
            if ($actual -ne $expected) { throw "The Unity asset input differs from the pinned revision: $relative" }
        }
    } else {
        $report.sourceCommit = git -C $Root rev-parse --verify HEAD
        if ($LASTEXITCODE -ne 0) { throw "Could not read the Unity source revision." }
        git -C $Root diff --quiet HEAD -- Assets AudioSource
        if ($LASTEXITCODE -ne 0) { throw "The Unity assets differ from HEAD, or Git could not verify them." }
    }

    $exporters = [ordered]@{
        inventory = "export_asset_bridge.mjs"
        "import-settings" = "export_unreal_import_settings.mjs"
        "sidecar-plan" = "export_unreal_sidecar_subset.mjs"
        "material-profiles" = "export_unreal_material_profiles.mjs"
        "material-factory-settings" = "export_unreal_material_factory.mjs"
        "audio-settings" = "export_unreal_audio_import_settings.mjs"
    }
    foreach ($stageName in $exporters.Keys) {
        $exporter = Join-Path $PSScriptRoot $exporters[$stageName]
        Invoke-BatchStage $stageName $node @($exporter, $Root, $runDirectory)
    }
    $bridge = Get-Content -LiteralPath (Join-Path $runDirectory "asset_bridge.json") -Raw -Encoding UTF8 | ConvertFrom-Json
    $meshes = @($bridge.files | Where-Object { $_.kind -eq "mesh" -and $_.unrealFolder })
    $textures = @($bridge.files | Where-Object kind -eq "texture")
    $sidecarPlan = Get-Content -LiteralPath (Join-Path $runDirectory "sidecar-plan.json") -Raw -Encoding UTF8 | ConvertFrom-Json
    $materialProfiles = Get-Content -LiteralPath (Join-Path $runDirectory "unreal_material_profiles.json") -Raw -Encoding UTF8 | ConvertFrom-Json
    $report.counts = [ordered]@{
        meshSources = $meshes.Count
        textures = $textures.Count
        sidecars = [int]$bridge.counts.sidecar
        sidecarsApplicable = @($sidecarPlan.accepted).Count
        sidecarsDeferred = @($sidecarPlan.deferred).Count
        materialProfiles = @($materialProfiles.profiles).Count
        materialProfilesDeferred = @($materialProfiles.deferredProfiles).Count
        fmodBanks = [int]$bridge.counts.'fmod-bank'
    }
    $report.deferred = @($bridge.files | Where-Object deferred | Select-Object source, deferred)
    $report.deferred += @($materialProfiles.deferredProfiles | Select-Object source, @{Name = "deferred"; Expression = {$_.reason}})
    $report.deferred += [ordered]@{
        source = "unreal_audio_import_settings.json"
        deferred = "Local audio and FMOD bank import is separate from this visual batch."
    }
    if ($PlanOnly) {
        $report.status = "planned"
        return
    }

    $lock = [IO.File]::Open((Join-Path $savedRoot "import.lock"), [IO.FileMode]::OpenOrCreate, [IO.FileAccess]::ReadWrite, [IO.FileShare]::None)
    Invoke-BatchStage "stair-exit-content" $node @((Join-Path $PSScriptRoot "stage_unreal_stair_exit_content.mjs"), $Root, $projectRoot, $report.sourceCommit)
    Invoke-BatchStage "landing-placards" $node @((Join-Path $PSScriptRoot "stage_unreal_landing_placards.mjs"), $Root, $projectRoot, $report.sourceCommit)
    $engine = & (Join-Path $PSScriptRoot "resolve_unreal_engine.ps1") -Root $Root -UnrealEditorCmd $UnrealEditorCmd
    $report.engineVersion = $engine.Version
    $common = @($project, "-unattended", "-nop4", "-nosourcecontrol", "-nosplash", "-nullrhi", "-NoZenStore", "-stdout", "-UTF8Output")
    $assetRoot = "/Game/FrontRooms/UnityImported"
    if ($FinalizeFrom) {
        $priorPath = (Resolve-Path -LiteralPath $FinalizeFrom).Path
        if (-not $priorPath.StartsWith($savedRoot + [IO.Path]::DirectorySeparatorChar, [StringComparison]::OrdinalIgnoreCase)) {
            throw "Finalize requires an ImportOnly report from this checkout."
        }
        $prior = Get-Content -LiteralPath $priorPath -Raw -Encoding UTF8 | ConvertFrom-Json
        if ($prior.status -ne "imported" -or $prior.sourceCommit -ne $report.sourceCommit -or $prior.engineVersion -ne $report.engineVersion) {
            throw "Finalize requires a successful ImportOnly report for the same Unity source and UE version."
        }
        $priorBridge = Join-Path (Split-Path -Parent $priorPath) "asset_bridge.json"
        $currentBridge = Join-Path $runDirectory "asset_bridge.json"
        if ((Get-FileHash -LiteralPath $priorBridge).Hash -ne (Get-FileHash -LiteralPath $currentBridge).Hash) {
            throw "The asset inventory differs from the successful visual import."
        }
        $report.visualImport = $priorPath
    } else {
        $meshSettings = Join-Path $runDirectory "unreal_import_settings.json"
        $textureSettings = Join-Path $runDirectory "unreal_texture_import_settings.json"
        Invoke-BatchStage "meshes" $engine.EditorCmd ($common + @(
            "-run=ImportAssets", "-dest=$assetRoot", "-importsettings=$meshSettings",
            "-ini:Engine:[ConsoleVariables]:Interchange.FeatureFlags.Import.FBX=False"
        ))
        Invoke-BatchStage "textures" $engine.EditorCmd ($common + @(
            "-run=ImportAssets", "-dest=$assetRoot/Textures", "-importsettings=$textureSettings"
        ))
    }

    foreach ($mesh in $meshes) {
        $folder = Join-Path $content $mesh.unrealFolder.Substring("/Game/".Length)
        if (-not (Get-ChildItem -LiteralPath $folder -Filter "*.uasset" -File -ErrorAction SilentlyContinue | Select-Object -First 1)) {
            $report.missingPackages += $mesh.source
        }
    }
    foreach ($texture in $textures) {
        $relative = $texture.unrealAsset.Substring("/Game/".Length).Split(".")[0]
        if (-not (Test-Path -LiteralPath (Join-Path $content "$relative.uasset") -PathType Leaf)) {
            $report.missingPackages += $texture.source
        }
    }
    if ($report.missingPackages.Count -ne 0) {
        throw "$($report.missingPackages.Count) expected import outputs are missing. See $reportPath"
    }

    if ($ImportOnly) {
        $report.status = "imported"
        return
    }


    $sidecarDirectory = Join-Path $runDirectory "sidecars"
    $sidecarReport = Join-Path $runDirectory "sidecar-report.json"
    Invoke-BatchStage "sidecars" $engine.EditorCmd ($common + @(
        "-run=FrontRoomsSidecar", "-ApplyToAssets", "-AssetForwardX", "-ExpectedCount=$($report.counts.sidecarsApplicable)",
        "-Sidecars=$sidecarDirectory", "-AssetRoot=$assetRoot", "-Report=$sidecarReport"
    ))
    $sidecarReloadReport = Join-Path $runDirectory "sidecar-reload-report.json"
    Invoke-BatchStage "sidecars-reload" $engine.EditorCmd ($common + @(
        "-run=FrontRoomsSidecar", "-VerifyAssets", "-AssetForwardX", "-ExpectedCount=$($report.counts.sidecarsApplicable)",
        "-Sidecars=$sidecarDirectory", "-AssetRoot=$assetRoot", "-Report=$sidecarReloadReport"
    ))
    $materialManifest = Join-Path $runDirectory "unreal_material_factory.json"
    $materialReport = Join-Path $runDirectory "material-report.json"
    Invoke-BatchStage "materials" $engine.EditorCmd ($common + @(
        "-run=FrontRoomsMaterialFactory", "-Manifest=$materialManifest", "-Report=$materialReport"
    ))
    $materialOutput = Get-Content -LiteralPath $materialReport -Raw -Encoding UTF8 | ConvertFrom-Json
    if (-not $materialOutput.surfaceBinding) { throw "The Unreal material report did not verify static mesh slot binding." }
    $report.counts["textureSettingsApplied"] = [int]$materialOutput.applied
    $report.counts["materialsGenerated"] = [int]$materialOutput.surfaceBinding.passedMaterials
    $report.counts["meshSlotsBound"] = [int]$materialOutput.surfaceBinding.boundSlots
    $report.counts["meshSlotsDeferred"] = [int]$materialOutput.surfaceBinding.unmappedSlotCount

    Invoke-BatchStage "sp2-f3-original-floor" $engine.EditorCmd ($common + @(
        "-run=FrontRoomsMaterialFactory", "-SP2F3LegacyOnly"
    ))

    $defaultCapture = Join-Path $projectRoot "Saved/UnityFoilExport/window-foil-meshes.json"
    $foilCapture = if ($WindowFoilCapture) { (Resolve-Path -LiteralPath $WindowFoilCapture).Path } else { $defaultCapture }
    if (Test-Path -LiteralPath $foilCapture -PathType Leaf) {
        $foil = Get-Content -LiteralPath $foilCapture -Raw -Encoding UTF8 | ConvertFrom-Json
        if ($foil.schema -ne "frontrooms.unity.window-foil-meshes" -or $foil.sourceCommit -ne $report.sourceCommit) {
            throw "Window foil mesh capture must come from the verified Unity source commit."
        }
        Invoke-BatchStage "window-foil-meshes" $engine.EditorCmd ($common + @(
            "-run=FrontRoomsWindowFoilMesh", "-Capture=$foilCapture"
        ))
    }

    Invoke-BatchStage "door-debris" $node @((Join-Path $PSScriptRoot "stage_unreal_door_debris.mjs"), $Root, $projectRoot)
    $hasDeferred = $report.deferred.Count -gt 0 -or $report.counts.sidecarsDeferred -gt 0 -or $report.counts.meshSlotsDeferred -gt 0
    $report.status = if ($hasDeferred) { "completed-with-deferred" } else { "passed" }
} catch {
    $report.status = "failed"
    $report.error = $_.Exception.Message
    throw
} finally {
    if ($lock) { $lock.Dispose() }
    Save-Report
    Write-Host "Unreal Unity asset report: $reportPath"
}
