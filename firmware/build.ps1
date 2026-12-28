# SPDX-FileCopyrightText: 2026 Michał Maciak (pirAACi)
# SPDX-License-Identifier: MPL-2.0
param(
    [Parameter(Mandatory)]
    [ValidateSet('setup', 'compile')]
    [string]$Action,
    [string]$Cli = 'arduino-cli',
    [switch]$Incremental,
    [ValidatePattern('^\d+\.\d+\.\d+$')]
    [string]$Release
)

$ErrorActionPreference = 'Stop'
$cliPath = (Get-Command $Cli -CommandType Application -ErrorAction SilentlyContinue | Select-Object -First 1).Source
if (-not $cliPath -and $Cli -eq 'arduino-cli') {
    $cliPath = Join-Path $env:ProgramFiles 'Arduino IDE/resources/app/lib/backend/resources/arduino-cli.exe'
}
if (-not $cliPath -or -not (Test-Path -LiteralPath $cliPath -PathType Leaf)) {
    throw 'Podaj lokalizacje arduino-cli.exe parametrem -Cli.'
}

$root = Split-Path $PSScriptRoot -Parent
$index = 'https://files.seeedstudio.com/arduino/package_seeeduino_boards_index.json'
$core = 'Seeeduino:nrf52'
$version = '1.1.13'
$utf8 = New-Object System.Text.UTF8Encoding($false)

function Invoke-Arduino([string[]]$Arguments) {
    & $cliPath @Arguments
    if ($LASTEXITCODE -ne 0) { throw "arduino-cli: exit $LASTEXITCODE" }
}

function Set-BoardStartup {
    $cpp = Join-Path $variant 'variant.cpp'
    $header = Join-Path $variant 'variant.h'
    $source = [IO.File]::ReadAllText($cpp)
    $before = 'pinMode\(VBAT_ENABLE, OUTPUT\);\r?\n    digitalWrite\(VBAT_ENABLE, HIGH\);'
    $after = "digitalWrite(VBAT_ENABLE, LOW);`n    pinMode(VBAT_ENABLE, OUTPUT_S0D1);"
    if ([regex]::Matches($source, $before).Count -eq 1) {
        $source = [regex]::Replace($source, $before, $after)
        $source = $source.Replace('Disable reading of the BAT voltage.', 'Keep the BAT divider grounded from application startup.')
        [IO.File]::WriteAllText($cpp, $source, $utf8)
    } elseif (-not $source.Contains($after)) {
        throw 'Nieznana inicjalizacja VBAT w pakiecie Seeed. Przerwano budowanie.'
    }

    $marker = '#define HEAD_MOUSE_SAFE_VBAT_STARTUP 1'
    if (-not [IO.File]::ReadAllText($header).Contains($marker)) {
        [IO.File]::AppendAllText($header, "`n$marker`n", $utf8)
    }
}

$previous = @{}
$mappedDrive = $null
try {
    # Arduino CLI expands NTFS short paths. A temporary drive keeps spaces and
    # non-ASCII characters out of the paths given to the pinned Windows tools.
    if ($Action -eq 'compile' -and $root -match '[^\x21-\x7e]') {
        foreach ($letter in 90..68) {
            $drive = [char]$letter + ':'
            if ([IO.Directory]::GetLogicalDrives() -contains ($drive + '\')) { continue }
            & subst.exe $drive $root
            if ($LASTEXITCODE -eq 0) { $mappedDrive = $drive; break }
        }
        if (-not $mappedDrive) { throw 'Brak wolnej litery dysku dla kompilatora ARM.' }
        $root = $mappedDrive + '\'
    }
    $privateDir = Join-Path $root '.arduino'
    $variant = Join-Path $privateDir "data/packages/Seeeduino/hardware/nrf52/$version/variants/Seeed_XIAO_nRF52840_Sense"
    $locations = @{
        ARDUINO_DIRECTORIES_DATA = (Join-Path $privateDir 'data')
        ARDUINO_DIRECTORIES_DOWNLOADS = (Join-Path $privateDir 'downloads')
        ARDUINO_DIRECTORIES_USER = (Join-Path $privateDir 'user')
    }
    foreach ($key in $locations.Keys) {
        $previous[$key] = [Environment]::GetEnvironmentVariable($key, 'Process')
        [Environment]::SetEnvironmentVariable($key, $locations[$key], 'Process')
    }
    if ($Action -eq 'setup') {
        Invoke-Arduino @('core', 'update-index', '--additional-urls', $index)
        Invoke-Arduino @('core', 'install', "$core@$version", '--additional-urls', $index)
        Invoke-Arduino @('lib', 'update-index')
        Invoke-Arduino @('lib', 'install', 'Seeed Arduino LSM6DS3@2.0.8')
    }
    Set-BoardStartup
    if ($Action -eq 'compile') {
        $destination = Join-Path $root 'build'
        if ($Release) { $destination = Join-Path $destination $Release }
        $compileArguments = @('compile', '--fqbn', "${core}:xiaonRF52840Sense",
            '--build-path', (Join-Path $privateDir 'build'), '--output-dir', $destination,
            (Join-Path $root 'firmware/HeadMouse'))
        if (-not $Incremental) { $compileArguments = @('compile', '--clean') + $compileArguments[1..($compileArguments.Length - 1)] }
        Invoke-Arduino $compileArguments
    }
} finally {
    foreach ($key in $previous.Keys) {
        [Environment]::SetEnvironmentVariable($key, $previous[$key], 'Process')
    }
    if ($mappedDrive) { & subst.exe $mappedDrive /D }
}
