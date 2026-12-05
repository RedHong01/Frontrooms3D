[CmdletBinding()]
param(
    [string] $DotNet = 'dotnet',
    [string] $Runtime = 'win-x64'
)

$ErrorActionPreference = 'Stop'
$glassRoot = $PSScriptRoot
$repoRoot = [IO.Path]::GetFullPath((Join-Path $glassRoot '../..'))
$project = Join-Path $glassRoot 'FrontRoomsGlassNative.csproj'
$cli = Get-Command $DotNet -ErrorAction Stop
$sdks = & $cli.Source --list-sdks
if ($LASTEXITCODE -ne 0 -or -not ($sdks -match '^10\.')) {
    throw '.NET SDK 10 is required to build the native glass library.'
}
if ($Runtime -eq 'win-x64') {
    $vswhere = Join-Path ${env:ProgramFiles(x86)} 'Microsoft Visual Studio/Installer/vswhere.exe'
    if (-not (Test-Path -LiteralPath $vswhere)) { throw 'Visual Studio Installer and MSVC are required for the Windows Native AOT build.' }
    $vs = & $vswhere -latest -products '*' -requires Microsoft.VisualStudio.Component.VC.Tools.x86.x64 -property installationPath
    if (!$vs) { throw 'Install the x64 MSVC C++ build tools and Windows SDK for Native AOT.' }
}

[xml]$inputs = Get-Content -LiteralPath $project -Raw
$paths = @($inputs.Project.ItemGroup.Compile | Where-Object { $_.Include } | ForEach-Object { $_.Include })
$paths += @('FractureMeshBuffer.cs', 'FrontRoomsGlassNative.cs', 'FrontRoomsGlassNative.csproj', 'build_native_glass.ps1')
$sourceFiles = @($paths | Sort-Object | ForEach-Object {
    $file = [IO.Path]::GetFullPath((Join-Path $glassRoot $_))
    if (-not (Test-Path -LiteralPath $file -PathType Leaf)) { throw "Glass build input is missing: $_" }
    [ordered]@{
        path = $file.Substring($repoRoot.Length + 1).Replace('\', '/')
        sha256 = (Get-FileHash -LiteralPath $file -Algorithm SHA256).Hash.ToLowerInvariant()
    }
})

$buildRoot = Join-Path $repoRoot 'Migration/Unreal/Saved/GlassNative'
$destination = Join-Path $buildRoot $Runtime
$artifacts = Join-Path $buildRoot 'Build'
& $cli.Source publish $project -r $Runtime -c Release -o $destination --artifacts-path $artifacts `
    --source 'https://api.nuget.org/v3/index.json' --nologo
if ($LASTEXITCODE -ne 0) { throw 'Native glass compilation failed.' }

$name = if ($Runtime.StartsWith('win-')) { 'FrontRoomsGlassNative.dll' }
    elseif ($Runtime.StartsWith('osx-')) { 'FrontRoomsGlassNative.dylib' }
    else { 'FrontRoomsGlassNative.so' }
$native = Join-Path $destination $name
if (-not (Test-Path -LiteralPath $native -PathType Leaf)) { throw "Native glass output is missing: $native" }

$report = [ordered]@{
    schema = 'frontrooms.unreal.glass-native-build'
    abi = 1
    runtime = $Runtime
    library = $name
    librarySha256 = (Get-FileHash -LiteralPath $native -Algorithm SHA256).Hash.ToLowerInvariant()
    sources = $sourceFiles
}
$manifest = Join-Path $destination 'source-sha256.json'
[IO.File]::WriteAllText($manifest, (($report | ConvertTo-Json -Depth 6) + "`n").Replace("`r`n", "`n"), [Text.UTF8Encoding]::new($false))
Write-Output $native
Write-Output $manifest
