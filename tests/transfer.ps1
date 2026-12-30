#Requires -Version 7.2
param(
    [Parameter(Mandatory)] [string]$GamePlugin,
    [Parameter(Mandatory)] [string]$ScratchRoot
)

$ErrorActionPreference = 'Stop'
function Get-TransferFixtureProcess {
    [CmdletBinding()]
    param([string[]]$Name)
    if ($Name -contains $runningGame) { [pscustomobject]@{ ProcessName = $runningGame } }
}
Set-Alias -Scope Script -Name Get-Process -Value Get-TransferFixtureProcess

$root = (Resolve-Path -LiteralPath $ScratchRoot).Path
$fixture = Join-Path $root ("transfer-" + [guid]::NewGuid().ToString('N'))
$move = Join-Path $PSScriptRoot '../packaging/Move-WorldSmith.ps1'
$local = Join-Path $fixture 'local'
$mods = Join-Path $fixture 'mods'
$defaults = Join-Path $mods 'worldsmith/settings.txt'
$file = Join-Path $local 'settings.txt'
$profile = Join-Path $mods 'PengBoy/profile.ini'
$backup = Join-Path $fixture 'backup'
$look = Join-Path $fixture 'look.json'
$settings = @{
    GameDirectory = $fixture
    WorldSmithDirectory = $local
    BackupDirectory = $backup
    LuciaLook = $look
}
[IO.Directory]::CreateDirectory($local) | Out-Null
try {
    [IO.Directory]::CreateDirectory((Join-Path $mods 'worldsmith')) | Out-Null
    Copy-Item -LiteralPath $GamePlugin -Destination $mods
    Set-Content -LiteralPath $defaults -Value "key_open=73`nshape_keep=1`nshape_remember=1`nkeeplook=6b13b6b43f959856:1"
    Set-Content -LiteralPath $file -Value @'
toggles=8000008020008a
speedo_unit=2
speedo_corner=1
god=1
ammo=1
stamina=0
weapons.fun=2
bond=4
temper=4,1
lock_money=3
shape.fbf1dae41545b75d=fbc18785:-0.275
shape_saved.example=keep
keeplook=6b13b6b43f959856:3,fbf1dae41545b75d:1
facefrom=6b13b6b43f959856:c109b0fcfa934ae2
skintone=6b13b6b43f959856:5;fbf1dae41545b75d:-10
'@
    Set-Content -LiteralPath $look -Value '{"who":"Lucia","shape":{"style":["f2dd4d8d:864b03ae:44e21c90f2dd4d8d:ff0f0401:0","09002d44:83bc550a:44e21c9009002d44:ff0f0401:0"]}}'
    $userHash = (Get-FileHash -LiteralPath $file).Hash
    $defaultsHash = (Get-FileHash -LiteralPath $defaults).Hash
    foreach ($runningGame in 'larp', 'tequila', 'tequila-native') {
        $refused = $false
        try { & $move @settings } catch { $refused = $_.Exception.Message -like 'Save and close the game*' }
        if (!$refused -or (Test-Path -LiteralPath $backup) -or (Test-Path -LiteralPath $profile)) {
            throw "Transfer did not stop before changing files while $runningGame was running."
        }
    }
    $runningGame = $null
    & $move @settings -WhatIf
    if ((Test-Path -LiteralPath $backup) -or (Test-Path -LiteralPath $profile) -or
        (Get-FileHash -LiteralPath $file).Hash -ne $userHash -or (Get-FileHash -LiteralPath $defaults).Hash -ne $defaultsHash) {
        throw 'Preview changed an input.'
    }
    & $move @settings
    if ((Get-FileHash -LiteralPath "$backup/worldsmith/settings.txt").Hash -ne $userHash -or
        (Get-FileHash -LiteralPath "$backup/mods/worldsmith/settings.txt").Hash -ne $defaultsHash) {
        throw 'A backup differs from its input.'
    }
    $current = ConvertFrom-StringData -StringData (Get-Content -LiteralPath $file -Raw)
    $bundle = ConvertFrom-StringData -StringData (Get-Content -LiteralPath $defaults -Raw)
    $moved = ConvertFrom-StringData -StringData (Get-Content -LiteralPath $profile -Raw)
    if ($current.lock_money -ne '0' -or $current.'weapons.fun' -ne '0' -or $current.facefrom -or $current.skintone -or
        $current.'shape.fbf1dae41545b75d' -or $current.'shape_saved.example' -ne 'keep' -or $current.keeplook -ne '6b13b6b43f959856:2' -or
        $bundle.key_open -ne '73' -or $bundle.shape_keep -ne '0' -or $current.toggles -ne '2') {
        throw 'WorldSmith still has overlapping locks or lost an unrelated setting.'
    }
    if ($moved.air -ne '1' -or $moved.nitrous -ne '1' -or $moved.speedometer -ne '1' -or
        $moved.speedUnit -ne '2' -or $moved.speedCorner -ne '1' -or $moved.Keys -match 'cash|buckme|savings|stash|wallet|money' -or
        $moved.'Jason.shape.fbc18785' -ne '-275' -or $moved.'Jason.shade' -ne '-10' -or $moved.'Lucia.shade' -ne '5' -or
        $moved.'Lucia.features' -ne 'c109b0fcfa934ae2' -or $moved.'Lucia.Hair' -ne 'f2dd4d8d 44e21c90 ff0f0401' -or
        $moved.'Lucia.Hair color' -ne '09002d44 44e21c90 ff0f0401' -or $moved.'Jason.lock.Hair' -ne '1' -or
        $moved.'Jason.temper' -ne '0' -or $moved.'Lucia.temper' -ne '3' -or $moved.effect -ne '2' -or $moved.focus -ne '1') {
        throw 'Incorrect transfer or unexpected money target.'
    }
    $again = (Get-FileHash -LiteralPath $profile).Hash
    $settings.BackupDirectory = Join-Path $fixture 'repeat'
    $refused = $false
    try { & $move @settings } catch { $refused = $_.Exception.Message -like 'A Peng Boy profile already exists*' }
    if (!$refused -or (Test-Path -LiteralPath $settings.BackupDirectory) -or (Get-FileHash -LiteralPath $profile).Hash -ne $again) {
        throw 'Repeat transfer overwrote an existing profile.'
    }
} finally {
    $path = (Resolve-Path -LiteralPath $fixture).Path
    if ($path -ne $fixture -or (Split-Path -Parent $path) -ne $root -or (Get-Item -LiteralPath $path).LinkType) { throw 'Unexpected test directory.' }
    Remove-Item -LiteralPath $path -Recurse -Force
}
