#Requires -Version 7.2
[CmdletBinding(SupportsShouldProcess)]
param(
    [Parameter(Mandatory)] [string]$GameDirectory,
    [Parameter(Mandatory)] [string]$BackupDirectory,
    [string]$WorldSmithDirectory = (Join-Path $env:LOCALAPPDATA 'worldsmith'),
    [string]$LuciaLook,
    [string]$JasonLook
)

$ErrorActionPreference = 'Stop'
if (Get-Process -Name 'tequila','tequila-native','vodka','larp','game_scarlett_master' -ErrorAction SilentlyContinue) {
    throw 'Save and close the game before moving locks.'
}
$mods = Join-Path (Resolve-Path -LiteralPath $GameDirectory).Path 'mods'
$profile = Join-Path $mods 'PengBoy/profile.ini'
$local = Join-Path (Resolve-Path -LiteralPath $WorldSmithDirectory).Path 'settings.txt'
$defaults = Join-Path $mods 'worldsmith/settings.txt'
if (!(Test-Path -LiteralPath (Join-Path $mods 'PengBoy.asi') -PathType Leaf)) {
    throw 'Install Peng Boy first.'
}
if (Test-Path -LiteralPath $profile) {
    throw 'A Peng Boy profile already exists. No files changed.'
}
if (Test-Path -LiteralPath $BackupDirectory) {
    throw 'Choose a new folder for the backup.'
}
$source = [ordered]@{}
$original = @{}
foreach ($file in $defaults, $local) {
    $original[$file] = [IO.File]::ReadAllText($file)
    foreach ($line in [IO.File]::ReadAllLines($file)) {
        if ($line -match '^([a-zA-Z0-9_.]+)=(.*)$') { $source[$Matches[1]] = $Matches[2] }
    }
}
if (!$source.Contains('toggles') -or !$source.Contains('temper') -or !$source.Contains('keeplook')) {
    throw 'Expected a WorldSmith 2026.12.21 profile.'
}
$toggle = [Convert]::ToUInt64($source.toggles, 16)
$settings = [ordered]@{
    version = 1
    health = [int]($source.god -eq '1')
    ammo = [int]($source.ammo -eq '1')
    stamina = [int]($source.stamina -eq '1')
    focus = [int](($toggle -band 8) -ne 0)
    fuel = [int](($toggle -band 0x200000) -ne 0)
    nitrous = [int](($toggle -band 0x80) -ne 0)
    speedometer = [int](($toggle -band 0x80000000L) -ne 0)
    air = [int](($toggle -band 0x80000000000000) -ne 0)
    effect = [int]$source['weapons.fun']
    relationship = [int]([int]$source.bond -gt 0)
}
if ($source.Contains('speedo_unit')) { $settings.speedUnit = [int]$source.speedo_unit }
if ($source.Contains('speedo_corner')) { $settings.speedCorner = [int]$source.speedo_corner }
if ($settings.relationship) { $settings.points = @(0, 0, 21, 61, 100)[[int]$source.bond] }
if ($source['value.fun_gap']) { $settings.delay = [int]([double]$source['value.fun_gap'] * 1000) }
if ($source['value.fun_near']) { $settings.distance = [int]$source['value.fun_near'] }
$overrides = @{
    god = '0'
    ammo = '0'
    stamina = '0'
    'weapons.fun' = '0'
    bond = '0'
    temper = '0,0'
    lock_money = '0'
    shape_keep = '0'
    toggles = ($toggle -band (-bnot [uint64]0x80000080200089)).ToString('x')
}
$actors = [ordered]@{ Jason = 'fbf1dae41545b75d'; Lucia = '6b13b6b43f959856' }
$appearance = @{ Jason = $JasonLook; Lucia = $LuciaLook }
$index = 0
foreach ($name in $actors.Keys) {
    $model = $actors[$name]
    $level = [int]($source.temper -split ',')[$index]
    if ($level -ge 1 -and $level -le 4) {
        $settings["$name.professional"] = 1
        $settings["$name.temper"] = 4 - $level
    }
    $index++
    if ($source["shape.$model"]) {
        foreach ($part in ($source["shape.$model"] -split ',')) {
            $id, $value = $part -split ':', 2
            if ($id -notmatch '^[0-9a-f]{8}$' -or [Math]::Abs([double]$value) -gt 3) {
                throw "Cannot represent $part for $name."
            }
            $settings["$name.shape.$($id.ToLowerInvariant())"] = [int]([double]$value * 1000)
        }
        $settings["$name.lock.Body"] = [int]($source.shape_keep -eq '1' -or $source.shape_remember -eq '1')
        $overrides["shape.$model"] = $null
    }
    if ($source.facefrom -match "(?:^|[,;])$model" + ':([0-9a-f]{16})(?:$|[,;])') {
        $settings["$name.features"] = $Matches[1]
        $settings["$name.strength"] = 100
        $settings["$name.lock.Face"] = 1
    }
    if ($source.skintone -match "(?:^|[,;])$model" + ':(-?\d+)(?:$|[,;])') {
        $adjustment = [int]$Matches[1]
        if ([Math]::Abs($adjustment) -gt 100) { throw 'This skin adjustment is out of range.' }
        $settings["$name.shade"] = $adjustment
        $settings["$name.lock.Tone"] = [int]($adjustment -ne 0)
    }
    if ($source.keeplook -match "(?:^|[,;])$model" + ':(\d+)(?:$|[,;])' -and ([int]$Matches[1] -band 1)) {
        $settings["$name.lock.Hair"] = 1
    }
    if ($appearance[$name]) {
        $look = Get-Content -LiteralPath $appearance[$name] -Raw | ConvertFrom-Json
        if ($look.who -ne $name) { throw "The supplied look is for a different character than $name." }
        foreach ($piece in $look.shape.style) {
            if ($piece -match '^([0-9a-f]{8}):(864b03ae|83bc550a):([0-9a-f]{8})\1:(ff[0-9a-f]{6}):') {
                $kind = if ($Matches[2] -eq '864b03ae') { 'Hair' } else { 'Hair color' }
                $settings["$name.$kind"] = "$($Matches[1]) $($Matches[3]) $($Matches[4])".ToLowerInvariant()
            }
        }
        if (!$settings["$name.Hair"]) { throw "No keyed hairstyle for $name." }
        $settings["$name.lock.Hair"] = 1
    }
}
foreach ($field in 'facefrom','skintone','keeplook') {
    $delimiter = if ($source[$field] -match ';') { ';' } else { ',' }
    $kept = foreach ($pair in ($source[$field] -split '[,;]')) {
        if (!$pair) { continue }
        $key, $value = $pair -split ':', 2
        if ($key -notin $actors.Values) { $pair; continue }
        if ($field -eq 'keeplook') {
            $flags = [int]$value -band (-bnot 1)
            if ($flags) { "$key" + ":$flags" }
        } elseif ($field -eq 'facefrom' -and $value -notmatch '^[0-9a-f]{16}$') {
            throw 'Unexpected face selection. No files changed.'
        }
    }
    $overrides[$field] = $kept -join $delimiter
}

$files = [ordered]@{}
foreach ($file in $defaults, $local) {
    $text = $original[$file]
    foreach ($entry in $overrides.GetEnumerator()) {
        $pattern = '(?m)^' + [regex]::Escape($entry.Key) + '=[^\r\n]*'
        if ($null -eq $entry.Value) {
            $text = [regex]::Replace($text, $pattern + '(?:\r?\n|$)', '')
        } else {
            $text = [regex]::Replace($text, $pattern, $entry.Key + '=' + $entry.Value)
        }
    }
    $files[$file] = $text
}
$files[$profile] = ($settings.GetEnumerator() | ForEach-Object { "$($_.Key)=$($_.Value)" }) -join [Environment]::NewLine
$files[$profile] += [Environment]::NewLine
Write-Output "Transferring $($settings.Count) preferences. Both money locks will be off. No balance will be set."
if (!$PSCmdlet.ShouldProcess($mods, 'Back up and transfer WorldSmith locks to Peng Boy')) { return }

$prior = [ordered]@{
    $defaults = (Join-Path $BackupDirectory 'mods/worldsmith/settings.txt')
    $local = (Join-Path $BackupDirectory 'worldsmith/settings.txt')
}
foreach ($file in $prior.Keys) {
    [IO.Directory]::CreateDirectory([IO.Path]::GetDirectoryName($prior[$file])) | Out-Null
    [IO.File]::Copy($file, $prior[$file])
    if ((Get-FileHash -LiteralPath $prior[$file]).Hash -ne (Get-FileHash -LiteralPath $file).Hash -or
        [IO.File]::ReadAllText($file) -cne $original[$file]) { throw 'Profile changed during backup.' }
}
[IO.Directory]::CreateDirectory([IO.Path]::GetDirectoryName($profile)) | Out-Null
$written = @()
try {
    foreach ($file in $files.Keys) {
        $pending = $file + '.victory-' + [guid]::NewGuid().ToString('N')
        try {
            [IO.File]::WriteAllText($pending, $files[$file])
            [IO.File]::Move($pending, $file, ($file -ne $profile))
            $written += $file
            if ([IO.File]::ReadAllText($file) -cne $files[$file]) { throw "Verification failed for $file." }
        } finally {
            if (Test-Path -LiteralPath $pending) { Remove-Item -LiteralPath $pending }
        }
    }
} catch {
    foreach ($file in $written) {
        if ($file -eq $profile) { Remove-Item -LiteralPath $file }
        else { [IO.File]::Copy($prior[$file], $file, $true) }
    }
    throw
}
Write-Output "Original files verified in $BackupDirectory"
Write-Output "Installed $profile"
