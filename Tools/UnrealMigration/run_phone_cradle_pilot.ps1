[CmdletBinding(DefaultParameterSetName = "Revision")]
param(
    [string]$Root,
    [Parameter(Mandatory = $true, ParameterSetName = "Revision")]
    [string]$UnityRevision,
    [Parameter(ParameterSetName = "Revision")]
    [string]$SourceRepository,
    [Parameter(ParameterSetName = "Revision")]
    [string]$PythonExe = "python",
    [Parameter(Mandatory = $true, ParameterSetName = "Bundle")]
    [string]$InputBundle,
    [string]$UnrealEditorCmd,
    [ValidateRange(60, 7200)][int]$StageTimeoutSeconds = 1800,
    [switch]$RepeatImport
)

$ErrorActionPreference = "Stop"
if ($env:OS -ne "Windows_NT") { throw "Run this pilot on a Windows test checkout with the Unreal Win64 toolchain." }

if (-not $Root) { $Root = Join-Path $PSScriptRoot "../.." }
$Root = (Resolve-Path -LiteralPath $Root).Path
$project = Join-Path $Root "Migration/Unreal/FrontRoomsss.uproject"
$projectRoot = Split-Path -Parent $project
$tools = Join-Path $Root "Tools/UnrealMigration"
$savedRoot = Join-Path $projectRoot "Saved/PhoneCradlePilot"
$projectSettings = Get-Content -LiteralPath $project -Raw -Encoding UTF8 | ConvertFrom-Json
if (@($projectSettings.TargetPlatforms).Count -ne 1 -or $projectSettings.TargetPlatforms[0] -ne "Win64") {
    throw "The pilot requires a Win64-only Unreal project."
}

# A distinct asset root makes a silent FBX import failure unable to use an older result.
$runId = [Guid]::NewGuid().ToString("N")
$assetRoot = "/Game/FrontRooms/PilotImported/Run_$runId"
$destination = "$assetRoot/Props/Kit_PhoneCradle"
$runDirectory = Join-Path $savedRoot $runId
New-Item -ItemType Directory -Path $runDirectory -Force | Out-Null
$reportPath = Join-Path $runDirectory "report.json"
$report = [ordered]@{
    schema = "frontrooms.unreal.phone-cradle-pilot-result"
    schemaVersion = 1
    status = "running"
    startedUtc = [DateTime]::UtcNow.ToString("o")
    finishedUtc = $null
    sourceCommit = $null
    inputManifestSha256 = $null
    unrealImplementationSha256 = $null
    engineVersion = $null
    assetRoot = $assetRoot
    repeated = [bool]$RepeatImport
    stages = @()
    error = $null
}

function Write-Utf8Json {
    param([string]$Path, $Value)
    # Native Unreal reads these files; explicitly avoid the default Windows PowerShell BOM.
    $json = $Value | ConvertTo-Json -Depth 10
    [IO.File]::WriteAllText($Path, $json + "`n", (New-Object Text.UTF8Encoding($false)))
}

function ConvertTo-NativeArgument {
    param([string]$Value)
    $prefix = ""
    # Unreal's FParse::Value expects opening quotes after '=' for paths with spaces.
    if ($Value -cmatch '^(-[^=\s]+=)(.*)$') {
        $prefix = $Matches[1]
        $Value = $Matches[2]
    }
    if ($Value.Length -gt 0 -and $Value -notmatch '[\s"]') { return $prefix + $Value }
    $escaped = [regex]::Replace([regex]::Replace($Value, '(\\*)"', '$1$1\"'), '(\\+)$', '$1$1')
    return $prefix + '"' + $escaped + '"'
}

function Invoke-PilotStage {
    param([string]$Name, [string]$Executable, [string[]]$ProcessArguments)
    $logPath = Join-Path $runDirectory "$Name.log"
    $stage = [ordered]@{ name = $Name; status = "running"; log = "$Name.log"; exitCode = $null }
    $report.stages += $stage
    Write-Utf8Json -Path $reportPath -Value $report
    Write-Host "PhoneCradle pilot: $Name"
    $process = New-Object Diagnostics.Process
    $process.StartInfo.FileName = $Executable
    $process.StartInfo.Arguments = (($ProcessArguments | ForEach-Object { ConvertTo-NativeArgument $_ }) -join " ")
    $process.StartInfo.WorkingDirectory = $Root
    $process.StartInfo.UseShellExecute = $false
    $process.StartInfo.CreateNoWindow = $true
    if ($Name -eq "export") { $process.StartInfo.EnvironmentVariables["PYTHONUTF8"] = "1" }
    $process.StartInfo.RedirectStandardOutput = $true
    $process.StartInfo.RedirectStandardError = $true
    try {
        if (-not $process.Start()) { throw "Could not start $Name." }
        $stdout = $process.StandardOutput.ReadToEndAsync()
        $stderr = $process.StandardError.ReadToEndAsync()
        $timedOut = -not $process.WaitForExit($StageTimeoutSeconds * 1000)
        if ($timedOut) {
            & "$env:SystemRoot/System32/taskkill.exe" /PID $process.Id /T /F | Out-Null
            $process.WaitForExit()
        }
        [IO.File]::WriteAllText($logPath, $stdout.Result + "`n" + $stderr.Result)
        $stage.exitCode = $process.ExitCode
        if ($timedOut) { throw "$Name timed out. See $logPath." }
        if ($process.ExitCode -ne 0) { throw "$Name exited $($process.ExitCode). See $logPath." }
        $stage.status = "passed"
    } catch {
        $stage.status = "failed"
        throw
    } finally {
        $process.Dispose()
        Write-Utf8Json -Path $reportPath -Value $report
    }
}

function Get-ImplementationFingerprint {
    $sources = @("Migration/Unreal/FrontRoomsss.uproject",
        "Tools/UnrealMigration/resolve_unreal_engine.ps1",
        "Tools/UnrealMigration/export_phone_cradle_pilot.py",
        "Tools/UnrealMigration/run_phone_cradle_pilot.ps1")
    foreach ($directory in @("Migration/Unreal/Config", "Migration/Unreal/Source", "Migration/UnrealCore")) {
        $sources += @(Get-ChildItem -LiteralPath (Join-Path $Root $directory) -Recurse -File | ForEach-Object {
            $_.FullName.Substring($Root.Length + 1).Replace("\", "/")
        })
    }
    $lines = @(($sources | Sort-Object) | ForEach-Object {
        $hash = (Get-FileHash -LiteralPath (Join-Path $Root $_) -Algorithm SHA256).Hash.ToLowerInvariant()
        "$hash  $_"
    })
    $sha = [Security.Cryptography.SHA256]::Create()
    try {
        $bytes = [Text.Encoding]::UTF8.GetBytes(($lines -join "`n") + "`n")
        return [BitConverter]::ToString($sha.ComputeHash($bytes)).Replace("-", "").ToLowerInvariant()
    } finally {
        $sha.Dispose()
    }
}

function Assert-Bundle {
    param([string]$Bundle)
    $manifestFile = Join-Path $Bundle "phone_cradle_manifest.json"
    $manifest = Get-Content -LiteralPath $manifestFile -Raw -Encoding UTF8 | ConvertFrom-Json
    if ($manifest.schema -cne "frontrooms.unreal.phone-cradle-pilot" -or
        $manifest.schemaVersion -ne 1 -or $manifest.sourceCommit -cnotmatch '^[0-9a-f]{40}$') {
        throw "Invalid PhoneCradle manifest."
    }
    if (@($manifest.files.PSObject.Properties).Count -ne $pilotFiles.Count) {
        throw "The bundle must contain exactly the four declared pilot files."
    }
    foreach ($relative in $pilotFiles) {
        $field = $manifest.files.PSObject.Properties[$relative]
        if ($null -eq $field) { throw "Missing bundle entry: $relative" }
        $localPath = Join-Path $Bundle $relative
        $item = Get-Item -LiteralPath $localPath
        if ($item.PSIsContainer -or $item.Length -ne $field.Value.bytes -or
            (Get-FileHash -LiteralPath $localPath -Algorithm SHA256).Hash -ne $field.Value.sha256) {
            throw "Bundle bytes do not match the manifest: $relative"
        }
    }
    if ($manifest.contract.noCollider -ne $true) { throw "The PhoneCradle must declare noCollider." }
    $anchorNames = @($manifest.contract.anchors.PSObject.Properties | ForEach-Object { $_.Name })
    foreach ($name in @("seat", "seat_up", "seat_front", "cord_in", "led_red", "led_green", "base")) {
        if ($anchorNames -cnotcontains $name) { throw "The PhoneCradle manifest is missing anchor $name." }
    }
    return $manifest
}

function Get-ManifestFingerprint {
    param([string]$Bundle)
    $manifestPath = Join-Path $Bundle "phone_cradle_manifest.json"
    return (Get-FileHash -LiteralPath $manifestPath -Algorithm SHA256).Hash.ToLowerInvariant()
}

function Assert-FrozenBundle {
    $null = Assert-Bundle -Bundle $bundle
    if ($report.inputManifestSha256 -cne (Get-ManifestFingerprint -Bundle $bundle)) {
        throw "The input manifest changed while the pilot was running."
    }
}

function Assert-SidecarResult {
    param([string]$Path, [switch]$Verify)
    $sidecar = Get-Content -LiteralPath $Path -Raw -Encoding UTF8 | ConvertFrom-Json
    if ($sidecar.valid -ne $true -or $sidecar.recordCount -ne 1 -or
        $sidecar.records[0].name -cne "Kit_PhoneCradle" -or
        $sidecar.records[0].anchorCount -ne $anchorCount -or $sidecar.records[0].noCollider -ne $true -or
        @($sidecar.assetErrors).Count -ne 0) {
        throw "Unexpected PhoneCradle sidecar report. See $Path."
    }
    if ($Verify) {
        if ($sidecar.assetVerificationRequested -ne $true -or $sidecar.assetVerifiedCount -ne 1) {
            throw "Unreal did not verify the reloaded mesh. See $Path."
        }
    } elseif ($sidecar.assetsRequested -ne $true -or $sidecar.assetAppliedCount -ne 1 -or
              $sidecar.assetAnchorCount -ne $anchorCount) {
        throw "Unreal did not apply the PhoneCradle sidecar. See $Path."
    }
    return $sidecar
}

$models = "Assets/Resources/Props/Models"
$pilotFiles = @(
    "$models/Kit_PhoneCradle.fbx", "$models/Kit_PhoneCradle.fbx.meta",
    "$models/Kit_PhoneCradle.json", "$models/Kit_PhoneCradle.json.meta"
)
$bundle = Join-Path $runDirectory "input"
$lock = $null
$exportParent = $null
try {
    # Each run owns a separate content folder. Compilation still shares this checkout's binaries.
    $lock = [IO.File]::Open((Join-Path $savedRoot "pilot.lock"), [IO.FileMode]::OpenOrCreate,
        [IO.FileAccess]::ReadWrite, [IO.FileShare]::None)
    $engine = & (Join-Path $tools "resolve_unreal_engine.ps1") -Root $Root -UnrealEditorCmd $UnrealEditorCmd
    $report.engineVersion = $engine.Version
    if ($engine.Version -ne "5.8.4") {
        throw "PhoneCradle acceptance requires UE 5.8.4. Detected $($engine.Version). Pass -UnrealEditorCmd for the matching editor."
    }
    $report.unrealImplementationSha256 = Get-ImplementationFingerprint
    if ($PSCmdlet.ParameterSetName -eq "Revision") {
        if (-not $SourceRepository) { $SourceRepository = $Root }
        $SourceRepository = (Resolve-Path -LiteralPath $SourceRepository).Path
        $python = (Get-Command -Name $PythonExe -CommandType Application -ErrorAction Stop | Select-Object -First 1).Source
        $tempDirectory = Join-Path ([IO.Path]::GetTempPath()) "FrontroomsPhoneCradle_$runId"
        $exportParent = (New-Item -ItemType Directory -Path $tempDirectory).FullName
        $InputBundle = Join-Path $exportParent "input"
        Invoke-PilotStage -Name "export" -Executable $python -ProcessArguments @(
            (Join-Path $tools "export_phone_cradle_pilot.py"), "--root", $SourceRepository,
            "--revision", $UnityRevision, "--output", $InputBundle
        )
    } else {
        $InputBundle = (Resolve-Path -LiteralPath $InputBundle).Path
    }
    New-Item -ItemType Directory -Path (Join-Path $bundle $models) -Force | Out-Null
    foreach ($relative in (@("phone_cradle_manifest.json") + $pilotFiles)) {
        Copy-Item -LiteralPath (Join-Path $InputBundle $relative) -Destination (Join-Path $bundle $relative)
    }
    $manifest = Assert-Bundle -Bundle $bundle
    $report.sourceCommit = $manifest.sourceCommit
    $report.inputManifestSha256 = Get-ManifestFingerprint -Bundle $bundle
    $anchorCount = @($manifest.contract.anchors.PSObject.Properties).Count

    $worker = Join-Path $runDirectory "build-worker.ps1"
    @'
param([string]$BuildScript, [string]$Project)
# The call operator runs the resolved Build.bat path. PowerShell supplies the
# project path as a single native argument even when it contains spaces.
& $BuildScript FrontRoomsEditor Win64 Development $Project -NoHotReloadFromIDE -NoUBA -WaitMutex
exit $LASTEXITCODE
'@ | Set-Content -LiteralPath $worker -Encoding UTF8
    Invoke-PilotStage -Name "compile" -Executable "$env:SystemRoot/System32/WindowsPowerShell/v1.0/powershell.exe" -ProcessArguments @(
        "-NoProfile", "-NonInteractive", "-File", $worker, "-BuildScript", $engine.BuildScript, "-Project", $project
    )

    $fbx = Join-Path $bundle "$models/Kit_PhoneCradle.fbx"
    $sidecars = Join-Path $bundle $models
    $settings = Join-Path $runDirectory "import-settings.json"
    Write-Utf8Json -Path $settings -Value @{
        ImportGroups = @(@{
            GroupName = "FrontRooms_PhoneCradlePilot"
            Filenames = @($fbx)
            DestinationPath = $destination
            FactoryName = "FbxFactory"
            bReplaceExisting = $true
            bSkipReadOnly = $false
            ImportSettings = @{
                bImportMesh = $true
                bImportAsSkeletal = $false
                bAutomatedImportShouldDetectType = $false
                bImportMaterials = $false
                bImportTextures = $false
                bConvertScene = $true
                bForceFrontXAxis = $true
                bConvertSceneUnit = $true
                StaticMeshImportData = @{
                    bConvertScene = $true
                    bForceFrontXAxis = $true
                    bConvertSceneUnit = $true
                    bAutoGenerateCollision = $false
                    bImportMeshLODs = $true
                    bCombineMeshes = $false
                }
            }
        })
    }
    $common = @($project, "-unattended", "-nop4", "-nosplash", "-nullrhi", "-NoZenStore", "-stdout", "-UTF8Output")
    $sidecarArgs = @("-run=FrontRoomsSidecar", "-Sidecars=$sidecars", "-AssetRoot=$assetRoot", "-AssetForwardX", "-ExpectedCount=1")
    $passes = @("first")
    if ($RepeatImport) { $passes += "repeat" }
    $firstMesh = $null
    $firstPackages = @()
    $meshFolder = Join-Path $projectRoot "Content/FrontRooms/PilotImported/Run_$runId/Props/Kit_PhoneCradle"
    foreach ($pass in $passes) {
        Assert-FrozenBundle
        if ($firstMesh) {
            $packageFile = ($firstMesh.Substring($destination.Length + 1).Split(".")[0]) + ".uasset"
            $packagePath = Join-Path $meshFolder $packageFile
            $beforeImport = (Get-Item -LiteralPath $packagePath).LastWriteTimeUtc
        }
        Invoke-PilotStage -Name "$pass-fbx" -Executable $engine.EditorCmd -ProcessArguments ($common + @(
            "-run=ImportAssets", "-importsettings=$settings", "-dest=$destination", "-nosourcecontrol",
            "-ini:Engine:[ConsoleVariables]:Interchange.FeatureFlags.Import.FBX=False"
        ))
        $packages = @(Get-ChildItem -LiteralPath $meshFolder -Filter "*.uasset" -File | Sort-Object Name | ForEach-Object { $_.Name })
        if ($packages.Count -eq 0) { throw "FBX import produced no asset packages in $meshFolder." }
        if ($firstMesh) {
            if ((Get-Item -LiteralPath $packagePath).LastWriteTimeUtc -le $beforeImport) {
                throw "Reimport did not save the existing mesh package: $packageFile"
            }
            if (Compare-Object -ReferenceObject $firstPackages -DifferenceObject $packages -CaseSensitive) {
                throw "Reimport changed the set of generated asset packages."
            }
        } else {
            $firstPackages = $packages
        }
        $applyReport = Join-Path $runDirectory "$pass-apply.json"
        Invoke-PilotStage -Name "$pass-sidecar" -Executable $engine.EditorCmd -ProcessArguments ($common + $sidecarArgs + @(
            "-ApplyToAssets", "-Report=$applyReport"
        ))
        $applied = Assert-SidecarResult -Path $applyReport

        $verifyReport = Join-Path $runDirectory "$pass-verify.json"
        Invoke-PilotStage -Name "$pass-reload" -Executable $engine.EditorCmd -ProcessArguments ($common + $sidecarArgs + @(
            "-VerifyAssets", "-Report=$verifyReport"
        ))
        $null = Assert-SidecarResult -Path $verifyReport -Verify
        if (@($applied.appliedAssets).Count -ne 1 -or -not $applied.appliedAssets[0].StartsWith("$destination/")) {
            throw "The sidecar ran against a mesh outside the pilot import destination."
        }
        $mesh = $applied.appliedAssets[0]
        if ($firstMesh -and $mesh -cne $firstMesh) { throw "Reimport uses a different mesh package: $mesh" }
        $firstMesh = $mesh
    }
    Assert-FrozenBundle
    if ($report.unrealImplementationSha256 -cne (Get-ImplementationFingerprint)) {
        throw "Unreal source or tools changed while the pilot was running."
    }
    $report.status = "passed"
} catch {
    $report.status = "failed"
    $report.error = $_.Exception.Message
    throw
} finally {
    if ($null -ne $lock) { $lock.Dispose() }
    if ($exportParent) { Remove-Item -LiteralPath $exportParent -Recurse -Force -ErrorAction SilentlyContinue }
    $report.finishedUtc = [DateTime]::UtcNow.ToString("o")
    Write-Utf8Json -Path $reportPath -Value $report
    Write-Host "PhoneCradle pilot report: $reportPath"
}
