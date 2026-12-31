$ErrorActionPreference = 'Stop'

$RepoRoot = Split-Path -Parent $PSScriptRoot
$BuildDir = Join-Path $RepoRoot 'build'
$DistDir = Join-Path $RepoRoot 'dist'
$QtPrefix = if ($env:DESKLOCK_QT_PREFIX) { $env:DESKLOCK_QT_PREFIX } elseif ($env:QT_PREFIX) { $env:QT_PREFIX } else { 'E:\Tools\Qt\6.9.3\msvc2022_64' }

$env:PATH = "$QtPrefix\bin;$env:PATH"
$env:QT_QPA_PLATFORM = 'offscreen'

$testExe = Join-Path $BuildDir 'desklock_tests.exe'
if (-not (Test-Path $testExe)) {
    throw "Missing test executable: $testExe"
}

Write-Host '==> Running DeskLock unit & offscreen UI tests...'
Push-Location $BuildDir
try {
    & $testExe -o -,txt
    if ($LASTEXITCODE -ne 0) {
        throw "Unit tests failed (exit $LASTEXITCODE)"
    }
} finally {
    Pop-Location
}

$distExe = Join-Path $DistDir 'DeskLock.exe'
if (Test-Path $distExe) {
    Write-Host '==> Verifying dist\DeskLock.exe --version...'
    $verOut = (& $distExe --version | Out-String).Trim()
    if ($LASTEXITCODE -ne 0 -or $verOut -notmatch '^DeskLock \d+\.\d+\.\d+$') {
        throw "DeskLock.exe --version unexpected output: '$verOut' (exit $LASTEXITCODE)"
    }
    Write-Host "CLI Output: $verOut"

    Write-Host '==> Verifying PE VersionInfo FileDescription encoding...'
    $fileDesc = (Get-Item $distExe).VersionInfo.FileDescription
    $expectedDesc = 'DeskLock 桌面布局守护'
    if ($fileDesc -ne $expectedDesc) {
        throw "PE FileDescription mismatch/garbled: '$fileDesc' (expected '$expectedDesc')"
    }
    Write-Host "PE FileDescription: $fileDesc"
}
