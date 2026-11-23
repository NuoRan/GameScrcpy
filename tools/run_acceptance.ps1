<#
.SYNOPSIS
    Runs the session acceptance counts on a connected phone, with every test's time bounded.

.DESCRIPTION
    The session tests default to five sessions and five launches so that a quick run on a desk is short. The
    acceptance asks for 100 sessions and 1000 launches, which the session tests read from GS_SESSION_TEST_CYCLES
    and GS_SESSION_TEST_LAUNCHES; this script sets both and runs only the session test program, so the counts in
    the run are the acceptance counts rather than a quick run that says so.

    The phone is named by GS_ADB_TEST_SERIAL, as for the tests themselves. -Cycles and -Launches change the
    counts. -Preset names the build preset whose tests to run (the default is msvc-debug).

.EXAMPLE
    $env:GS_ADB_TEST_SERIAL = 'emulator-5556'
    .\tools\run_acceptance.ps1

.EXAMPLE
    .\tools\run_acceptance.ps1 -Preset msvc-release -Cycles 100 -Launches 1000
#>
[CmdletBinding()]
param(
    [string]$Preset = 'msvc-debug',
    [int]$Cycles = 100,
    [int]$Launches = 1000,
    [string]$Serial = $env:GS_ADB_TEST_SERIAL
)

$ErrorActionPreference = 'Stop'

if (-not $Serial) {
    throw 'GS_ADB_TEST_SERIAL is not set: name the phone or emulator to run the acceptance on.'
}
if ($Cycles -lt 1 -or $Launches -lt 1) {
    throw 'The acceptance counts must be at least 1.'
}

$root = Split-Path $PSScriptRoot -Parent
$env:GS_ADB_TEST_SERIAL = $Serial
$env:GS_SESSION_TEST_CYCLES = "$Cycles"
$env:GS_SESSION_TEST_LAUNCHES = "$Launches"

Write-Host "Acceptance on $Serial: $Cycles sessions, $Launches launches, preset $Preset in $root"
Push-Location $root
try {
    & ctest --preset $Preset --output-on-failure -R '^gs_session_device_tests$'
    if ($LASTEXITCODE -ne 0) {
        throw "the acceptance run failed (exit code $LASTEXITCODE)"
    }
} finally {
    Pop-Location
}
Write-Host 'Acceptance run passed; the counts above are the acceptance counts.'