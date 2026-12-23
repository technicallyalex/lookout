param(
    [Parameter(Mandatory)] [string] $Installer,
    [Parameter(Mandatory)] [string] $Package,
    [Parameter(Mandatory)] [string] $ReportDirectory,
    [string] $PreviousPackage
)

$ErrorActionPreference = 'Stop'
$Installer = (Resolve-Path -LiteralPath $Installer).Path
$Package = (Resolve-Path -LiteralPath $Package).Path
$report = (New-Item -ItemType Directory -Path $ReportDirectory -Force).FullName
$sandbox = (New-Item -ItemType Directory -Path (Join-Path $report ([Guid]::NewGuid().ToString('N')))).FullName
$temp = (New-Item -ItemType Directory -Path (Join-Path $sandbox 'temp')).FullName
$appData = (New-Item -ItemType Directory -Path (Join-Path $sandbox 'AppData')).FullName
$programData = (New-Item -ItemType Directory -Path (Join-Path $sandbox 'ProgramData')).FullName
$powerShell = Join-Path $env:SystemRoot 'System32/WindowsPowerShell/v1.0/powershell.exe'
$installScript = Join-Path (Split-Path $PSScriptRoot -Parent) 'installer/install.ps1'

function Invoke-FixtureProcess([string] $File, [string] $Arguments, [int] $Expected, [string] $Label) {
    $start = [Diagnostics.ProcessStartInfo]::new($File, $Arguments)
    $start.UseShellExecute = $false
    $start.CreateNoWindow = $true
    $start.WindowStyle = [Diagnostics.ProcessWindowStyle]::Hidden
    $start.EnvironmentVariables['ProgramData'] = $programData
    $start.EnvironmentVariables['APPDATA'] = $appData
    $start.EnvironmentVariables['TEMP'] = $temp
    $start.EnvironmentVariables['TMP'] = $temp
    $process = [Diagnostics.Process]::Start($start)
    try {
        if (!$process.WaitForExit(180000)) { throw "$Label timed out in $sandbox." }
        if ($process.ExitCode -ne $Expected) { throw "$Label returned $($process.ExitCode). Expected $Expected." }
    } finally { $process.Dispose() }
    Write-Output "PASS $Label"
}

Invoke-FixtureProcess $Installer '--unknown-option --silent --elevated' 1 'Setup rejects unknown switches'
Invoke-FixtureProcess $Installer "--verify --wait-for-obs $PID" 1 'Queued setup rejects an unrelated process'
$screens = Join-Path $report 'installer-snapshots'
Invoke-FixtureProcess $Installer ('--preview-dir "' + $screens + '"') 0 'Hidden native installer capture'
if ((Get-ChildItem -LiteralPath $screens -Filter '*.png' -File).Count -ne 28 -or
    (Get-ChildItem -LiteralPath (Join-Path $screens 'motion') -Filter '*.png' -File).Count -ne 56) {
    throw 'Installer capture matrix is incomplete.'
}
Invoke-FixtureProcess $Installer '--verify' 0 'Embedded payload verification'

Add-Type -AssemblyName System.IO.Compression
Add-Type -AssemblyName System.IO.Compression.FileSystem
$incompletePackage = Join-Path $sandbox 'missing-manifest-entry.zip'
Copy-Item -LiteralPath $Package -Destination $incompletePackage
$archive = [IO.Compression.ZipFile]::Open($incompletePackage, [IO.Compression.ZipArchiveMode]::Update)
try {
    $entry = $archive.Entries | Where-Object { $_.FullName.Replace('\','/') -eq 'lookout/FILELIST.json' }
    $reader = [IO.StreamReader]::new($entry.Open())
    try { $manifest = $reader.ReadToEnd() | ConvertFrom-Json } finally { $reader.Dispose() }
    $withoutReadme = @($manifest | Where-Object { $_.path -ne 'README.md' })
    if ($withoutReadme.Count -ne $manifest.Count - 1) { throw 'The portable package did not include the expected README entry.' }
    $name = $entry.FullName
    $entry.Delete()
    $writer = [IO.StreamWriter]::new($archive.CreateEntry($name).Open(), [Text.UTF8Encoding]::new($false))
    try { $writer.Write((ConvertTo-Json -InputObject $withoutReadme)) } finally { $writer.Dispose() }
} finally { $archive.Dispose() }
$result = Join-Path $sandbox 'manifest-result.txt'
$arguments = '-NoLogo -NoProfile -NonInteractive -ExecutionPolicy Bypass -File "{0}" -VerifyOnly -Package "{1}" -Result "{2}"' -f $installScript,$incompletePackage,$result
Invoke-FixtureProcess $powerShell $arguments 1 'Installer rejects a file missing from the package manifest'
if (!(Get-Content -LiteralPath $result -Raw).Contains('missing from the manifest: README.md')) {
    throw 'The installer rejected the package for an unexpected reason.'
}

if (!$PreviousPackage) { return }
if (Get-Process obs64 -ErrorAction SilentlyContinue) {
    Write-Output 'SKIP isolated install and upgrade because OBS is open.'
    return
}
$archive = [IO.Compression.ZipFile]::OpenRead($Package)
try {
    $entry = $archive.Entries | Where-Object { $_.FullName.Replace('\','/') -eq 'lookout/BUILDINFO.json' }
    $reader = [IO.StreamReader]::new($entry.Open())
    try { $expected = $reader.ReadToEnd() | ConvertFrom-Json } finally { $reader.Dispose() }
} finally { $archive.Dispose() }

function Assert-InstalledPackage([string] $Destination) {
    $actual = Get-Content -LiteralPath (Join-Path $Destination 'BUILDINFO.json') -Raw | ConvertFrom-Json
    if ($actual.version -ne $expected.version -or
        (Get-FileHash -LiteralPath (Join-Path $Destination 'lookout.dll')).Hash -ne $expected.dllSha256 -or
        (Get-FileHash -LiteralPath (Join-Path $Destination 'ui/lookout-ui.exe')).Hash -ne $expected.rendererSha256) {
        throw 'The isolated installation does not match the verified package.'
    }
}
$freshPlugins = Join-Path $programData 'obs-studio/plugins'
Invoke-FixtureProcess $Installer '--silent --elevated' 0 'Fresh installation into an isolated ProgramData'
Assert-InstalledPackage (Join-Path $freshPlugins 'lookout')

$programData = (New-Item -ItemType Directory -Path (Join-Path $sandbox 'UpgradeProgramData')).FullName
$upgradePlugins = Join-Path $programData 'obs-studio/plugins'
Expand-Archive -LiteralPath $PreviousPackage -DestinationPath $upgradePlugins
$target = Join-Path $upgradePlugins 'lookout'
$old = Get-Content -LiteralPath (Join-Path $target 'BUILDINFO.json') -Raw | ConvertFrom-Json
if ($old.version -eq $expected.version) { throw 'Choose a previous build with a different version for upgrade QA.' }
$legacy = Join-Path $upgradePlugins 'obs-sentinel'
New-Item -ItemType Directory -Path (Join-Path $legacy 'ui') -Force | Out-Null
Copy-Item -LiteralPath (Join-Path $target 'lookout.dll') -Destination (Join-Path $legacy 'obs-sentinel.dll')
Copy-Item -LiteralPath (Join-Path $target 'ui/lookout-ui.exe') -Destination (Join-Path $legacy 'ui/lookout-ui.exe')
$settings = Join-Path $appData 'obs-studio/plugin_config/lookout/lookout.ini'
New-Item -ItemType Directory -Path (Split-Path $settings -Parent) -Force | Out-Null
Set-Content -LiteralPath $settings -Value '[General]', 'panelDesign=cobalt'
$settingsHash = (Get-FileHash -LiteralPath $settings).Hash
Invoke-FixtureProcess $Installer '--silent --elevated' 0 "Isolated upgrade from $($old.version)"
Assert-InstalledPackage $target
if ((Get-FileHash -LiteralPath $settings).Hash -ne $settingsHash -or
    (Test-Path -LiteralPath $legacy) -or
    (Get-ChildItem -LiteralPath $upgradePlugins -Force | Where-Object { $_.Name.StartsWith('.lookout-') })) {
    throw 'Upgrade changed the settings fixture or left an obsolete plugin or staging folder.'
}
Write-Output 'PASS Upgrade preserves settings and removes the previous plugin and staging folders'

$programData = (New-Item -ItemType Directory -Path (Join-Path $sandbox 'ForeignProgramData')).FullName
$unknown = (New-Item -ItemType Directory -Path (Join-Path $programData 'obs-studio/plugins/lookout') -Force).FullName
$marker = Join-Path $unknown 'unrelated.txt'
Set-Content -LiteralPath $marker -Value 'Preserve this directory'
Invoke-FixtureProcess $Installer '--silent --elevated' 1 'Setup refuses to replace an unrecognized folder'
if (!(Test-Path -LiteralPath $marker) -or (Get-ChildItem -LiteralPath $unknown -Force).Count -ne 1) {
    throw 'The unrecognized folder changed.'
}
