param(
    [switch]$SkipBuild,
    [switch]$Reconfigure,
    [switch]$RegenerateArt
)

$ErrorActionPreference = 'Stop'

$RepoRoot = Split-Path -Parent $PSScriptRoot
$DistDir = Join-Path $RepoRoot 'dist'
$ReleaseDir = Join-Path $RepoRoot 'release'
$VersionFile = Join-Path $RepoRoot 'VERSION'
$NsiScript = Join-Path $RepoRoot 'packaging\windows\deskmoor-installer.nsi'
$IcoPath = Join-Path $RepoRoot 'assets\deskmoor.ico'
$WelcomeBmp = Join-Path $RepoRoot 'packaging\windows\assets\welcome.bmp'
$HeaderBmp = Join-Path $RepoRoot 'packaging\windows\assets\header.bmp'

$Makensis = if ($env:DESKMOOR_MAKENSIS) {
    $env:DESKMOOR_MAKENSIS
} elseif (Get-Command makensis.exe -ErrorAction SilentlyContinue) {
    (Get-Command makensis.exe).Source
} elseif (Test-Path 'E:\Tools\nsis\makensis.exe') {
    'E:\Tools\nsis\makensis.exe'
} else {
    throw 'Missing NSIS compiler (makensis.exe). Set DESKMOOR_MAKENSIS.'
}

$AppVersion = (Get-Content -Path $VersionFile -Raw).Trim()
if ($AppVersion -notmatch '^\d+\.\d+\.\d+$') {
    throw "Invalid VERSION format '$AppVersion'; expected X.Y.Z"
}

if ($RegenerateArt -or -not (Test-Path $IcoPath) -or -not (Test-Path $WelcomeBmp) -or -not (Test-Path $HeaderBmp)) {
    Write-Host '==> Generating DeskMoor app icon and installer artwork...'
    $QtPrefix = if ($env:DESKMOOR_QT_PREFIX) { $env:DESKMOOR_QT_PREFIX } elseif ($env:QT_PREFIX) { $env:QT_PREFIX } else { 'E:\Tools\Qt\6.9.3\msvc2022_64' }
    $MsvcSetup = if ($env:DESKMOOR_MSVC_SETUP) { $env:DESKMOOR_MSVC_SETUP } else { 'E:\Tools\msvc\setup_x64.bat' }
    $ToolsBuild = Join-Path $RepoRoot 'build\tools'
    New-Item -ItemType Directory -Force -Path $ToolsBuild | Out-Null

    if (Test-Path $MsvcSetup) {
        $envLines = cmd /c "`"$MsvcSetup`" >nul && set"
        foreach ($line in $envLines) {
            $idx = $line.IndexOf('=')
            if ($idx -gt 0) {
                [System.Environment]::SetEnvironmentVariable($line.Substring(0, $idx), $line.Substring($idx + 1), 'Process')
            }
        }
    }
    $env:PATH = "$QtPrefix\bin;$env:PATH"

    $artExe = Join-Path $ToolsBuild 'render-assets.exe'
    & cl.exe /nologo /EHsc /std:c++20 /Zc:__cplusplus /permissive- /O2 /MD /utf-8 `
        "/I$QtPrefix\include" `
        "/I$QtPrefix\include\QtCore" `
        "/I$QtPrefix\include\QtGui" `
        "/I$QtPrefix\include\QtWidgets" `
        (Join-Path $PSScriptRoot 'render-assets.cpp') `
        "/Fe:$artExe" `
        "/Fo:$ToolsBuild\\" `
        /link "/LIBPATH:$QtPrefix\lib" Qt6Core.lib Qt6Gui.lib Qt6Widgets.lib
    if ($LASTEXITCODE -ne 0) {
        throw "render-assets compile failed (exit $LASTEXITCODE)"
    }
    & $artExe $RepoRoot
    if ($LASTEXITCODE -ne 0) {
        throw "render-assets failed (exit $LASTEXITCODE)"
    }
}

if (-not $SkipBuild) {
    $buildScript = Join-Path $PSScriptRoot 'build-release.ps1'
    if ($Reconfigure) {
        & $buildScript -Reconfigure
    } else {
        & $buildScript
    }
    if ($LASTEXITCODE -ne 0) {
        throw "Release build failed (exit $LASTEXITCODE)"
    }
}

$mainExe = Join-Path $DistDir 'DeskMoor.exe'
if (-not (Test-Path $mainExe)) {
    throw "Missing dist\DeskMoor.exe"
}

New-Item -ItemType Directory -Force -Path $ReleaseDir | Out-Null

# 扫描 dist/ 生成白名单精准卸载清单，严禁 RMDir /r
$NsisBuildDir = Join-Path $RepoRoot 'build\nsis'
New-Item -ItemType Directory -Force -Path $NsisBuildDir | Out-Null
$UninstallManifest = Join-Path $NsisBuildDir 'uninstall-manifest.nsh'
$distRootNorm = [System.IO.Path]::GetFullPath($DistDir).TrimEnd('\', '/')

$manifestLines = [System.Collections.Generic.List[string]]::new()
$manifestLines.Add('; Auto-generated whitelist uninstall manifest for DeskMoor')
$distFiles = Get-ChildItem -Path $DistDir -File -Recurse | Sort-Object FullName
foreach ($f in $distFiles) {
    $rel = $f.FullName.Substring($distRootNorm.Length).TrimStart('\', '/')
    $manifestLines.Add(('Delete "$INSTDIR\{0}"' -f $rel))
}
$distDirs = Get-ChildItem -Path $DistDir -Directory -Recurse | Sort-Object -Property @{
    Expression = {
        $rel = $_.FullName.Substring($distRootNorm.Length).TrimStart('\', '/')
        ($rel.Split('\').Count)
    }; Descending = $true
}, @{
    Expression = { $_.FullName.Length }; Descending = $true
}
foreach ($d in $distDirs) {
    $rel = $d.FullName.Substring($distRootNorm.Length).TrimStart('\', '/')
    $manifestLines.Add(('RMDir "$INSTDIR\{0}"' -f $rel))
}
$utf8NoBom = New-Object System.Text.UTF8Encoding($false)
[System.IO.File]::WriteAllLines($UninstallManifest, $manifestLines, $utf8NoBom)
Write-Host ("==> Generated whitelist uninstall manifest ({0} files, {1} subdirs)" -f $distFiles.Count, $distDirs.Count)

Write-Host ("==> Building single-file installer DeskMoor-Setup-{0}.exe via NSIS..." -f $AppVersion)
& $Makensis /INPUTCHARSET UTF8 "/DAPP_VERSION=$AppVersion" "/DUNINSTALL_MANIFEST=$UninstallManifest" /V2 $NsiScript
if ($LASTEXITCODE -ne 0) {
    throw "makensis failed (exit $LASTEXITCODE)"
}

$setupExe = Join-Path $ReleaseDir ("DeskMoor-Setup-{0}.exe" -f $AppVersion)
if (-not (Test-Path $setupExe)) {
    throw "Expected installer not produced: $setupExe"
}

$info = Get-Item $setupExe
$hash = (Get-FileHash -Path $setupExe -Algorithm SHA256).Hash
$sumFile = Join-Path $ReleaseDir 'SHA256SUMS.txt'
$allInstallers = @()
$allInstallers += Get-ChildItem -Path $ReleaseDir -Filter 'DeskMoor-Setup-*.exe'
$allInstallers += Get-ChildItem -Path $ReleaseDir -Filter 'DeskLock-Setup-*.exe'
$allInstallers = $allInstallers | Sort-Object Name -Unique
$sumLines = foreach ($item in $allInstallers) {
    $h = (Get-FileHash -Path $item.FullName -Algorithm SHA256).Hash.ToLowerInvariant()
    "{0}  {1}" -f $h, $item.Name
}
$sumLines | Set-Content -Path $sumFile -Encoding ASCII
Write-Host ("==> Installer ready: {0} ({1:N2} MB)" -f $info.FullName, ($info.Length / 1MB))
Write-Host ("==> SHA256: {0}" -f $hash)
