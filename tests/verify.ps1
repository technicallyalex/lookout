param(
    [ValidateSet('All', 'Quick', 'Native', 'Desktop')]
    [string] $Scope = 'All',
    [string] $ObsBin = (Join-Path $env:ProgramFiles 'obs-studio/bin/64bit'),
    [string] $NativeBuild,
    [string] $QuickBuild,
    [string] $ReportDirectory,
    [switch] $Snapshots,
    [switch] $AllowDesktopInteraction
)

$ErrorActionPreference = 'Stop'
if ($Scope -eq 'Desktop' -and !$AllowDesktopInteraction) {
    throw 'Desktop QA uses Windows capture, focus, and mouse input. Pass -AllowDesktopInteraction when you can spare the desktop.'
}
if ($Snapshots -and $Scope -notin 'All', 'Quick') {
    throw '-Snapshots requires -Scope All or Quick.'
}
$project = Split-Path $PSScriptRoot -Parent
$configuration = 'RelWithDebInfo'
if (!$NativeBuild) { $NativeBuild = Join-Path $project 'build' }
if (!$QuickBuild) { $QuickBuild = Join-Path $project 'build-quick' }
$report = if ($ReportDirectory) { $ReportDirectory } else { Join-Path $NativeBuild ('qa/' + (Get-Date -Format 'yyyyMMdd-HHmmss-fff')) }
$report = (New-Item -ItemType Directory -Path $report -Force).FullName
Write-Host "QA results: $report"

function Get-BuildCache([string] $Build) {
    $path = Join-Path $Build 'CMakeCache.txt'
    if (!(Test-Path -LiteralPath $path)) {
        throw "Configure $Build first using the commands in lookout's README."
    }
    $cache = @{}
    foreach ($line in Get-Content -LiteralPath $path) {
        if ($line -match '^(CMAKE_COMMAND|CMAKE_CTEST_COMMAND|Qt6_DIR):[^=]+=(.+)$') {
            $cache[$Matches[1]] = $Matches[2]
        }
    }
    return $cache
}

function Check-Exit([string] $Step) {
    if ($LASTEXITCODE -ne 0) { throw "$Step failed (exit $LASTEXITCODE)." }
}

function Use-ObsRuntime {
    if (!(Test-Path -LiteralPath (Join-Path $ObsBin 'obs.dll'))) {
        throw "OBS runtime missing at $ObsBin. Use -ObsBin to specify the OBS bin/64bit folder."
    }
    $tempDir = Join-Path $report 'test-temp'
    New-Item -ItemType Directory -Path $tempDir -Force | Out-Null
    $env:PATH = "$ObsBin;$($previous.PATH)"
    $env:QT_PLUGIN_PATH = $ObsBin
    $env:QT_QPA_PLATFORM_PLUGIN_PATH = Join-Path $ObsBin 'platforms'
    $env:QML_IMPORT_PATH = ''
    $env:TEMP = $env:TMP = $tempDir
}

function Use-QuickRuntime {
    $cache = Get-BuildCache $QuickBuild
    $qt = (Get-Item -LiteralPath $cache.Qt6_DIR).Parent.Parent.Parent.FullName
    $env:PATH = "$(Join-Path $qt 'bin');$($previous.PATH)"
    $env:QT_PLUGIN_PATH = Join-Path $qt 'plugins'
    $env:QT_QPA_PLATFORM_PLUGIN_PATH = Join-Path $qt 'plugins/platforms'
    $env:QML_IMPORT_PATH = Join-Path $qt 'qml'
}

function Invoke-Checks([string] $Build, [string] $Name, [string] $ReportName) {
    $cache = Get-BuildCache $Build
    & $cache.CMAKE_COMMAND --build $Build --config $configuration --parallel 1
    Check-Exit "$Name build"
    & $cache.CMAKE_CTEST_COMMAND --test-dir $Build -C $configuration --parallel 4 --output-on-failure `
        --output-junit (Join-Path $report "$ReportName.xml")
    Check-Exit "$Name tests"
}

$qaVariables = 'LOOKOUT_QUICK_QA', 'LOOKOUT_GPU_CAPTURE',
    'LOOKOUT_WGC_QA', 'LOOKOUT_REPLAY_QA', 'LOOKOUT_SCREENSHOT', 'LOOKOUT_OBS_ROOT'
$previous = @{}
foreach ($name in $qaVariables + @('PATH', 'QT_PLUGIN_PATH', 'QT_QPA_PLATFORM_PLUGIN_PATH',
        'QML_IMPORT_PATH', 'QT_QPA_PLATFORM', 'QT_QUICK_BACKEND', 'QT_FORCE_STDERR_LOGGING',
        'LOOKOUT_QA_SNAPSHOTS', 'TEMP', 'TMP', 'MSBUILDDISABLENODEREUSE')) {
    $previous[$name] = [Environment]::GetEnvironmentVariable($name)
}

try {
    foreach ($name in $qaVariables) { [Environment]::SetEnvironmentVariable($name, $null) }
    $env:LOOKOUT_QA_SNAPSHOTS = $null
    if ($Scope -ne 'Desktop') { $env:QT_QPA_PLATFORM = 'minimal:enable_fonts' }
    $env:MSBUILDDISABLENODEREUSE = '1'
    if ($Scope -in 'All', 'Quick') {
        Use-QuickRuntime
        if ($Snapshots) {
            $env:LOOKOUT_QA_SNAPSHOTS = Join-Path $report 'snapshots'
            New-Item -ItemType Directory -Path $env:LOOKOUT_QA_SNAPSHOTS -Force | Out-Null
        }
        Invoke-Checks $quickBuild 'Qt Quick' 'quick'
    }
    if ($Scope -in 'All', 'Native') {
        Use-ObsRuntime
        Invoke-Checks $nativeBuild 'OBS integration' 'native'
    }
    if ($Scope -eq 'All' -and $Snapshots) {
        $paletteFixture = Join-Path $env:LOOKOUT_QA_SNAPSHOTS 'panel-theme-fixtures.json'
        if (!(Test-Path -LiteralPath $paletteFixture -PathType Leaf)) { throw 'The native palette fixture is missing.' }
        Use-QuickRuntime
        $env:QT_QUICK_BACKEND = 'software'
        $env:QT_FORCE_STDERR_LOGGING = '1'
        & (Join-Path $QuickBuild "$configuration/lookout-qml-tests.exe") -platform 'minimal:enable_fonts' `
            -input (Join-Path $PSScriptRoot 'qml/tst_overlay_render.qml') LookoutOverlayRender::test_chartThemeSnapshots
        Check-Exit 'Panel theme snapshots'
    }
    if ($Scope -eq 'Desktop') {
        Use-ObsRuntime
        $renderer = Join-Path $project 'dist/lookout/ui/lookout-ui.exe'
        $builtRenderer = Join-Path $quickBuild "$configuration/lookout-ui.exe"
        if (!(Test-Path -LiteralPath $renderer) -or !(Test-Path -LiteralPath $builtRenderer) -or
            (Get-FileHash -LiteralPath $renderer).Hash -ne (Get-FileHash -LiteralPath $builtRenderer).Hash) {
            throw 'Package the current renderer with installer/package.ps1 before running desktop QA.'
        }
        $cache = Get-BuildCache $nativeBuild
        & $cache.CMAKE_COMMAND --build $nativeBuild --config $configuration --parallel 1 --target lookout-startup-tests
        Check-Exit 'Desktop harness build'
        $evidence = Join-Path $nativeBuild ('desktop-qa/' + (Get-Date -Format 'yyyyMMdd-HHmmss'))
        New-Item -ItemType Directory -Path $evidence -Force | Out-Null
        $env:LOOKOUT_QUICK_QA = $renderer
        $env:LOOKOUT_GPU_CAPTURE = Join-Path $evidence 'overlay'
        $env:LOOKOUT_WGC_QA = $env:LOOKOUT_REPLAY_QA = '1'
        $env:LOOKOUT_OBS_ROOT = (Get-Item -LiteralPath $ObsBin).Parent.Parent.FullName
        Push-Location -LiteralPath $ObsBin
        try {
            & (Join-Path $nativeBuild "$configuration/lookout-startup-tests.exe") -platform windows 2>&1 |
                Tee-Object -FilePath (Join-Path $evidence 'desktop.log')
            Check-Exit 'Windows desktop QA'
        }
        finally { Pop-Location }
    }
}
finally {
    foreach ($name in $previous.Keys) { [Environment]::SetEnvironmentVariable($name, $previous[$name]) }
}
