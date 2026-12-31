param(
    [switch]$Reconfigure
)

$ErrorActionPreference = 'Stop'

$RepoRoot = Split-Path -Parent $PSScriptRoot
$BuildDir = Join-Path $RepoRoot 'build'
$DistDir = Join-Path $RepoRoot 'dist'

function Resolve-ToolPath {
    param(
        [string]$EnvValue,
        [string[]]$Candidates,
        [string]$CommandName
    )
    if ($EnvValue -and (Test-Path $EnvValue)) { return $EnvValue }
    foreach ($c in $Candidates) {
        if ($c -and (Test-Path $c)) { return $c }
    }
    if ($CommandName) {
        $cmd = Get-Command $CommandName -ErrorAction SilentlyContinue
        if ($cmd) { return $cmd.Source }
    }
    return $null
}

$QtPrefix = Resolve-ToolPath -EnvValue $(if ($env:DESKMOOR_QT_PREFIX) { $env:DESKMOOR_QT_PREFIX } else { $env:QT_PREFIX }) `
    -Candidates @('E:\Tools\Qt\6.9.3\msvc2022_64', 'D:\Qt\6.9.3\msvc2022_64', 'C:\Qt\6.9.3\msvc2022_64') `
    -CommandName $null
if (-not $QtPrefix) {
    throw 'Qt 6 prefix not found. Set DESKMOOR_QT_PREFIX or QT_PREFIX.'
}

$MsvcSetup = Resolve-ToolPath -EnvValue $env:DESKMOOR_MSVC_SETUP `
    -Candidates @('E:\Tools\msvc\setup_x64.bat') `
    -CommandName $null
if ($MsvcSetup) {
    Write-Host '==> Loading MSVC + Win11 SDK environment...'
    $envLines = cmd /c "`"$MsvcSetup`" >nul && set"
    if ($LASTEXITCODE -ne 0) {
        throw "Failed to load $MsvcSetup (exit $LASTEXITCODE)"
    }
    foreach ($line in $envLines) {
        $idx = $line.IndexOf('=')
        if ($idx -gt 0) {
            [System.Environment]::SetEnvironmentVariable($line.Substring(0, $idx), $line.Substring($idx + 1), 'Process')
        }
    }
} elseif (-not (Get-Command cl.exe -ErrorAction SilentlyContinue)) {
    throw 'MSVC compiler not found. Set DESKMOOR_MSVC_SETUP or launch from Developer Shell.'
}

$extraPaths = @(
    $env:DESKMOOR_CMAKE_BIN,
    $env:DESKMOOR_NINJA_BIN,
    'E:\Tools\cmake\bin',
    'E:\Tools\ninja',
    "$QtPrefix\bin"
) | Where-Object { $_ -and (Test-Path $_) }
if ($extraPaths.Count -gt 0) {
    $env:PATH = (($extraPaths -join ';') + ';' + $env:PATH)
}

$cacheFile = Join-Path $BuildDir 'CMakeCache.txt'
if ($Reconfigure -or -not (Test-Path $cacheFile)) {
    Write-Host '==> Configuring CMake (Release / Ninja)...'
    if (Test-Path $cacheFile) { Remove-Item $cacheFile -Force }
    & cmake -S $RepoRoot -B $BuildDir -G Ninja -DCMAKE_BUILD_TYPE=Release "-DCMAKE_PREFIX_PATH=$QtPrefix"
    if ($LASTEXITCODE -ne 0) {
        throw "CMake configure failed (exit $LASTEXITCODE)"
    }
}

Write-Host '==> Building Release targets...'
& cmake --build $BuildDir --config Release
if ($LASTEXITCODE -ne 0) {
    throw "CMake build failed (exit $LASTEXITCODE)"
}

Write-Host '==> Deploying standalone package to dist/...'
$runningDistProcs = Get-Process -ErrorAction SilentlyContinue | Where-Object {
    $_.Path -and $_.Path.StartsWith($DistDir, [System.StringComparison]::OrdinalIgnoreCase)
}
if ($runningDistProcs) {
    $runningDistProcs | Stop-Process -Force
    Start-Sleep -Milliseconds 400
}
if (Test-Path $DistDir) {
    Remove-Item $DistDir -Recurse -Force
}
New-Item -ItemType Directory -Force -Path $DistDir | Out-Null

$mainExe = Join-Path $BuildDir 'DeskMoor.exe'
if (-not (Test-Path $mainExe)) {
    throw "Build output missing: $mainExe"
}
Copy-Item $mainExe $DistDir -Force

& "$QtPrefix\bin\windeployqt.exe" --release --no-translations --compiler-runtime --no-system-d3d-compiler --no-opengl-sw --no-quick-import --dir $DistDir (Join-Path $DistDir 'DeskMoor.exe')
if ($LASTEXITCODE -ne 0) {
    throw "windeployqt failed (exit $LASTEXITCODE)"
}

# 瘦身清理无关运行时组件
foreach ($unusedDll in @('opengl32sw.dll', 'dxcompiler.dll', 'dxil.dll')) {
    $p = Join-Path $DistDir $unusedDll
    if (Test-Path $p) { Remove-Item $p -Force }
}
foreach ($unusedDir in @('tls', 'networkinformation', 'generic')) {
    $p = Join-Path $DistDir $unusedDir
    if (Test-Path $p) { Remove-Item $p -Recurse -Force }
}
$imgFmtDir = Join-Path $DistDir 'imageformats'
if (Test-Path $imgFmtDir) {
    $keepImgDlls = @('qico.dll', 'qsvg.dll')
    Get-ChildItem $imgFmtDir -Filter '*.dll' | Where-Object { $keepImgDlls -notcontains $_.Name } | Remove-Item -Force
}

foreach ($legalDoc in @('LICENSE', 'NOTICE', 'THIRD_PARTY_LICENSES.md')) {
    $docSrc = Join-Path $RepoRoot $legalDoc
    if (Test-Path $docSrc) {
        Copy-Item $docSrc (Join-Path $DistDir $legalDoc) -Force
    }
}

Write-Host "==> dist/ ready: $DistDir"
