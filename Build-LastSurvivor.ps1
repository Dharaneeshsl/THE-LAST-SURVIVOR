[CmdletBinding()]
param(
    [Parameter(Mandatory)]
    [string]$EngineRoot,
    [switch]$Package,
    [switch]$CheckGame
)

$ErrorActionPreference = 'Stop'
$projectFile = Join-Path $PSScriptRoot 'MyProject.uproject'
$engine = (Resolve-Path -LiteralPath $EngineRoot).Path
$buildTool = Join-Path $engine 'Engine/Build/BatchFiles/Build.bat'
$automationTool = Join-Path $engine 'Engine/Build/BatchFiles/RunUAT.bat'
$maps = @('UrbanStrike', 'DarkForest', 'FinalStand')
if ($CheckGame -and $Package) { throw 'Choose either -CheckGame or -Package.' }
if (-not $CheckGame) {
    foreach ($map in $maps) {
        $mapFile = Join-Path $PSScriptRoot "Content/LastSurvivor/Maps/$map.umap"
        if (-not (Test-Path -LiteralPath $mapFile -PathType Leaf)) {
            throw "Campaign map missing: $mapFile"
        }
    }
}
if (-not (Test-Path -LiteralPath $buildTool -PathType Leaf)) {
    throw "Unreal build tools were not found at $engine"
}

$utf8 = [System.Text.UTF8Encoding]::new($false)
$originalDescriptor = [IO.File]::ReadAllText($projectFile)
$descriptor = $originalDescriptor | ConvertFrom-Json
if (-not ($descriptor.PSObject.Properties.Name -contains 'Modules')) {
    $descriptor | Add-Member -MemberType NoteProperty -Name Modules -Value @()
}
if (-not ($descriptor.Modules | Where-Object Name -eq 'LastSurvivor')) {
    $descriptor.Modules = @($descriptor.Modules) + @(
        [pscustomobject]@{ Name = 'LastSurvivor'; Type = 'Runtime'; LoadingPhase = 'Default' }
    )
}

if ($CheckGame) {
    # Keep content-only startup intact. Each check gets a clean source snapshot.
    $check = Join-Path $PSScriptRoot ('Saved/Checks/' + [guid]::NewGuid().ToString('N').Substring(0,8))
    New-Item -ItemType Directory -Path $check -Force | Out-Null
    Copy-Item -LiteralPath (Join-Path $PSScriptRoot 'Source') -Destination $check -Recurse
    $checkProject = Join-Path $check 'MyProject.uproject'
    [IO.File]::WriteAllText($checkProject, ($descriptor | ConvertTo-Json -Depth 20), $utf8)
    & $buildTool MyProject Win64 Development "-Project=$checkProject" -NoHotReloadFromIDE -MaxParallelActions=1 -NoPCH -NoSharedPCH -NoUBA
    if ($LASTEXITCODE -ne 0) { throw "Win64 game build failed with exit code $LASTEXITCODE." }
    return
}

$buildSucceeded = $false
try {
    [IO.File]::WriteAllText($projectFile, ($descriptor | ConvertTo-Json -Depth 20) + [Environment]::NewLine, $utf8)
    & $buildTool MyProjectEditor Win64 Development "-Project=$projectFile" -NoHotReloadFromIDE
    if ($LASTEXITCODE -ne 0) { throw "Unreal Editor build failed with exit code $LASTEXITCODE." }
    $buildSucceeded = $true
}
finally {
    if (-not $buildSucceeded) {
        [IO.File]::WriteAllText($projectFile, $originalDescriptor, $utf8)
    }
}

$config = Join-Path $PSScriptRoot 'Config/DefaultEngine.ini'
$originalConfig = [IO.File]::ReadAllText($config)
$startup = '/Game/LastSurvivor/Maps/UrbanStrike.UrbanStrike'
$updatedConfig = $originalConfig -replace '(?m)^GameDefaultMap=.*$', "GameDefaultMap=$startup"
$updatedConfig = $updatedConfig -replace '(?m)^EditorStartupMap=.*$', "EditorStartupMap=$startup"
$updatedConfig = $updatedConfig -replace '(?m)^GlobalDefaultGameMode=.*$', 'GlobalDefaultGameMode=/Script/LastSurvivor.SurvivorMode'
if ($updatedConfig -notmatch '(?m)^\[/Script/NavigationSystem\.RecastNavMesh\]') {
    $updatedConfig = $updatedConfig.TrimEnd() + [Environment]::NewLine + [Environment]::NewLine +
        '[/Script/NavigationSystem.RecastNavMesh]' + [Environment]::NewLine + 'RuntimeGeneration=Dynamic' + [Environment]::NewLine
}
[IO.File]::WriteAllText($config, $updatedConfig, $utf8)

if ($Package) {
    $mapList = ($maps | ForEach-Object { "/Game/LastSurvivor/Maps/$_" }) -join '+'
    $output = Join-Path $PSScriptRoot 'Saved/Packaged'
    $options = @('BuildCookRun', "-project=$projectFile", '-platform=Win64', '-clientconfig=Development', '-noP4',
        '-build', '-cook', '-stage', '-pak', '-archive', "-map=$mapList", "-archivedirectory=$output", '-unattended')
    & $automationTool @options
    if ($LASTEXITCODE -ne 0) { throw "Windows packaging failed with exit code $LASTEXITCODE." }
}
