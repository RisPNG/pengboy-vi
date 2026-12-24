[CmdletBinding(SupportsShouldProcess)]
param(
    [Parameter(Mandatory)]
    [string]$GameDirectory
)

$ErrorActionPreference = 'Stop'
$game = (Resolve-Path -LiteralPath $GameDirectory).Path
$mods = Join-Path $game 'mods'
$hook = Join-Path $mods 'ViceHook.dll'
$inputFiles = Join-Path $PSScriptRoot 'mods'
$source = Join-Path $inputFiles 'PengBoy.asi'
$target = Join-Path $mods 'PengBoy.asi'
$trainer = Join-Path $inputFiles 'PengBoy'
$legacy = Join-Path $mods 'VictoryTrainer.asi'
$legacyProfile = Join-Path $mods 'VictoryTrainer\profile.ini'
$profile = 'PengBoy\profile.ini'
$backup = Join-Path $game ('PengBoy backups\' + (Get-Date -Format 'yyyyMMdd-HHmmss-fff'))
$retired = Join-Path $backup 'VictoryTrainer.asi'

if (!(Test-Path -LiteralPath $hook -PathType Leaf)) {
    throw 'Choose the runtime directory containing mods\ViceHook.dll.'
}
$loader = [IO.File]::OpenRead($hook)
try {
    $loaderHash = (Get-FileHash -InputStream $loader -Algorithm SHA256).Hash
} finally {
    $loader.Dispose()
}
if ($loaderHash -ne '46392D8109BB86EBF2135725B2AD0A5AEFC13C855D362841B74A8F68CBEB6DB0') {
    throw 'This package targets the ViceHook 0.29.2 Windows x64 release. Verify the loader version before installing.'
}
foreach ($path in 'PengBoy.asi', 'PengBoy\README.md', 'PengBoy\LICENSE', 'PengBoy\dev\README.md', 'PengBoy\assets\icons\avatar-penguin.png', 'PengBoy\assets\prompts\F2.png') {
    if (!(Test-Path -LiteralPath (Join-Path $inputFiles $path) -PathType Leaf)) {
        throw 'Extract the complete trainer ZIP before running this script.'
    }
}
if ((Resolve-Path -LiteralPath $inputFiles).Path -eq $mods) {
    throw 'The package is already in the game directory.'
}
if (Get-Process -Name 'vodka','larp','game_scarlett_master' -ErrorAction SilentlyContinue) {
    throw 'Save and close the game before installing.'
}
$upgrade = Test-Path -LiteralPath $legacy -PathType Leaf
$payload = @(Get-Item -LiteralPath $source, (Join-Path $trainer 'README.md'), (Join-Path $trainer 'LICENSE'))
$payload += Get-ChildItem -LiteralPath (Join-Path $trainer 'dev') -File | Where-Object { $_.Extension -in '.md', '.png' }
$payload += Get-ChildItem -LiteralPath (Join-Path $trainer 'licenses') -File
$payload += Get-ChildItem -LiteralPath (Join-Path $trainer 'assets') -Recurse -Filter '*.png' -File
if ((Test-Path -LiteralPath $legacyProfile -PathType Leaf) -and !(Test-Path -LiteralPath (Join-Path $mods $profile))) {
    $payload += Get-Item -LiteralPath $legacyProfile
}
$action = 'Install Peng Boy with its icons, prompts and manual'
if ($upgrade) { $action += ' and back up VictoryTrainer.asi' }
if (!$PSCmdlet.ShouldProcess($mods, $action)) { return }

$written = @()
try {
    if ($upgrade) {
        New-Item -ItemType Directory -Path $backup | Out-Null
        Move-Item -LiteralPath $legacy -Destination $retired
    }
    foreach ($file in $payload) {
        $relative = if ($file.FullName -eq $legacyProfile) { $profile } else { $file.FullName.Substring($inputFiles.Length + 1) }
        $destination = Join-Path $mods $relative
        if (Test-Path -LiteralPath $destination -PathType Leaf) {
            if ((Get-FileHash -LiteralPath $destination).Hash -eq (Get-FileHash -LiteralPath $file.FullName).Hash) { continue }
            $prior = Join-Path $backup $relative
            New-Item -ItemType Directory -Force -Path (Split-Path -Parent $prior) | Out-Null
            Copy-Item -LiteralPath $destination -Destination $prior
        }
        New-Item -ItemType Directory -Force -Path (Split-Path -Parent $destination) | Out-Null
        $written += $relative
        Copy-Item -LiteralPath $file.FullName -Destination $destination -Force
        if ((Get-FileHash -LiteralPath $destination).Hash -ne (Get-FileHash -LiteralPath $file.FullName).Hash) {
            throw "Verification failed for $relative"
        }
    }
} catch {
    foreach ($relative in $written) {
        $destination = Join-Path $mods $relative
        $prior = Join-Path $backup $relative
        if (Test-Path -LiteralPath $prior -PathType Leaf) {
            Copy-Item -LiteralPath $prior -Destination $destination -Force
        } elseif (Test-Path -LiteralPath $destination -PathType Leaf) {
            Remove-Item -LiteralPath $destination -Force
        }
    }
    if ($upgrade -and (Test-Path -LiteralPath $retired -PathType Leaf) -and !(Test-Path -LiteralPath $legacy)) {
        Move-Item -LiteralPath $retired -Destination $legacy
    }
    throw
}
Write-Output "Verified $target"
Write-Output 'Tap F2 to toggle Peng Boy. Hold F2 to return it to the top left. F3 handles vehicles and F4 clears police attention in story mode.'
if (Test-Path -LiteralPath $backup) { Write-Output "Previous files saved in $backup" }
