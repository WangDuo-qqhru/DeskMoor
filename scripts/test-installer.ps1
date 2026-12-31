$ErrorActionPreference = 'Stop'

$RepoRoot = Split-Path -Parent $PSScriptRoot
$ReleaseDir = Join-Path $RepoRoot 'release'
$DistDir = Join-Path $RepoRoot 'dist'
$Version = (Get-Content -Path (Join-Path $RepoRoot 'VERSION') -Raw).Trim()
$SetupExe = Join-Path $ReleaseDir ("DeskMoor-Setup-{0}.exe" -f $Version)
$TestRoot = Join-Path $RepoRoot 'build\installer-test'
$RegUninstall = 'HKCU:\Software\Microsoft\Windows\CurrentVersion\Uninstall\DeskMoor'
$RegAppPaths = 'HKCU:\Software\Microsoft\Windows\CurrentVersion\App Paths\DeskMoor.exe'

if (-not (Test-Path $SetupExe)) {
    throw "Missing installer: $SetupExe"
}

if (Test-Path $TestRoot) {
    Remove-Item $TestRoot -Recurse -Force
}
New-Item -ItemType Directory -Force -Path $TestRoot | Out-Null

function Invoke-SilentProcess {
    param([string]$FilePath, [string]$Arguments)
    $p = Start-Process -FilePath $FilePath -ArgumentList $Arguments -Wait -PassThru
    if ($p.ExitCode -ne 0) {
        throw "Process '$FilePath $Arguments' exited with $($p.ExitCode)"
    }
}

try {
    # 用例 A：父目录自动追加 \DeskMoor + 父目录文件完好 + EstimatedSize 精确
    Write-Host '==> Case A: Parent dir auto-append & EstimatedSize...'
    $caseAParent = Join-Path $TestRoot 'caseA_parent'
    New-Item -ItemType Directory -Force -Path $caseAParent | Out-Null
    $keepParentFile = Join-Path $caseAParent 'keep_me.txt'
    'do not touch' | Set-Content -Path $keepParentFile -Encoding UTF8

    Invoke-SilentProcess -FilePath $SetupExe -Arguments "/S /D=$caseAParent"
    $caseAInstall = Join-Path $caseAParent 'DeskMoor'
    if (-not (Test-Path (Join-Path $caseAInstall 'DeskMoor.exe'))) {
        throw 'Case A failed: DeskMoor.exe not installed under caseA_parent\DeskMoor'
    }
    if (-not (Test-Path $keepParentFile)) {
        throw 'Case A failed: parent file keep_me.txt was lost'
    }
    $regItem = Get-ItemProperty -Path $RegUninstall
    $distKb = [math]::Round(((Get-ChildItem $DistDir -File -Recurse | Measure-Object -Property Length -Sum).Sum) / 1KB)
    $estKb = [int]$regItem.EstimatedSize
    if ($estKb -le 0 -or [math]::Abs($estKb - $distKb) -gt 4096) {
        throw "Case A failed: EstimatedSize=$estKb KB vs dist=$distKb KB"
    }
    Write-Host "Case A PASS (EstimatedSize=$estKb KB, dist=$distKb KB)"

    # 用例 B：白名单安全卸载（保护安装目录内用户个人文件）
    Write-Host '==> Case B: Whitelist safe uninstall...'
    $userPersonal = Join-Path $caseAInstall 'user_personal_note.txt'
    'personal layout note' | Set-Content -Path $userPersonal -Encoding UTF8

    Invoke-SilentProcess -FilePath (Join-Path $caseAInstall 'Uninstall.exe') -Arguments '/S'
    Start-Sleep -Milliseconds 600
    if (Test-Path (Join-Path $caseAInstall 'DeskMoor.exe')) {
        throw 'Case B failed: DeskMoor.exe still exists after uninstall'
    }
    if (-not (Test-Path $userPersonal)) {
        throw 'Case B failed: user_personal_note.txt was deleted by uninstaller!'
    }
    Write-Host 'Case B PASS (App files removed, user_personal_note.txt preserved)'

    # 用例 C：防套娃安装 + 干净卸载零残留
    Write-Host '==> Case C: Anti-nesting & clean uninstall...'
    $caseCInstall = Join-Path $TestRoot 'caseC\DeskMoor'
    Invoke-SilentProcess -FilePath $SetupExe -Arguments "/S /D=$caseCInstall"
    if (Test-Path (Join-Path $caseCInstall 'DeskMoor\DeskMoor.exe')) {
        throw 'Case C failed: Nested DeskMoor\DeskMoor detected!'
    }
    if (-not (Test-Path (Join-Path $caseCInstall 'DeskMoor.exe'))) {
        throw 'Case C failed: DeskMoor.exe missing in caseC\DeskMoor'
    }
    Invoke-SilentProcess -FilePath (Join-Path $caseCInstall 'Uninstall.exe') -Arguments '/S'
    Start-Sleep -Milliseconds 600
    if (Test-Path $caseCInstall) {
        throw "Case C failed: $caseCInstall directory still remains after clean uninstall"
    }
    Write-Host 'Case C PASS (No nesting, directory cleanly removed)'
} finally {
    Remove-Item $RegUninstall -ErrorAction SilentlyContinue
    Remove-Item $RegAppPaths -ErrorAction SilentlyContinue
    Remove-Item $TestRoot -Recurse -Force -ErrorAction SilentlyContinue
}
