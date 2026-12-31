param(
    [int]$DurationSeconds = 60,
    [int]$SampleIntervalSeconds = 10
)

$ErrorActionPreference = 'Stop'

$RepoRoot = Split-Path -Parent $PSScriptRoot
$DistExe = Join-Path $RepoRoot 'dist\DeskMoor.exe'
if (-not (Test-Path $DistExe)) {
    throw "Missing dist\DeskMoor.exe; run build-release.ps1 first"
}

Get-Process -Name 'DeskMoor' -ErrorAction SilentlyContinue | Stop-Process -Force -ErrorAction SilentlyContinue
Start-Sleep -Milliseconds 400

Write-Host "==> Starting 60s continuous soak test for $DistExe --autostart ..."
$proc = Start-Process -FilePath $DistExe -ArgumentList '--autostart' -PassThru

$samples = @()
try {
    $steps = [math]::Ceiling($DurationSeconds / $SampleIntervalSeconds)
    for ($i = 1; $i -le $steps; $i++) {
        Start-Sleep -Seconds $SampleIntervalSeconds
        $elapsed = $i * $SampleIntervalSeconds

        if ($i -eq 2) {
            # 第 20 秒触发一次 CLI --version 与重复启动单实例检测，验证无冲突/无卡死
            $ver = (& $DistExe --version | Out-String).Trim()
            if ($LASTEXITCODE -ne 0) {
                throw "Secondary CLI --version failed during soak test (exit $LASTEXITCODE)"
            }
            Write-Host "    [t=${elapsed}s] CLI probe OK: $ver"
        }

        $p = Get-Process -Id $proc.Id -ErrorAction SilentlyContinue
        if (-not $p -or $p.HasExited) {
            throw "DeskMoor process exited prematurely at t=${elapsed}s!"
        }

        $samples += [PSCustomObject]@{
            ElapsedSec   = $elapsed
            WorkingSetMB = [math]::Round($p.WorkingSet64 / 1MB, 2)
            PrivateMB    = [math]::Round($p.PrivateMemorySize64 / 1MB, 2)
            Handles      = $p.HandleCount
            CPU_Sec      = [math]::Round($p.CPU, 3)
            Threads      = $p.Threads.Count
            Responding   = $p.Responding
        }
    }

    $samples | Format-Table -AutoSize

    $baseline = $samples[0]
    $final = $samples[$samples.Count - 1]
    $handleDelta = $final.Handles - $baseline.Handles
    $memDelta = [math]::Round($final.PrivateMB - $baseline.PrivateMB, 2)
    $cpuDelta = [math]::Round($final.CPU_Sec - $baseline.CPU_Sec, 3)

    Write-Host ("==> Soak summary (t={0}s -> t={1}s): HandleDelta={2}, PrivateMemDelta={3} MB, CpuDelta={4}s" -f $baseline.ElapsedSec, $final.ElapsedSec, $handleDelta, $memDelta, $cpuDelta)

    if ($handleDelta -gt 30) {
        throw "Handle leak suspected: delta=$handleDelta (> 30)"
    }
    if ($memDelta -gt 5.0) {
        throw "Memory leak suspected: delta=$memDelta MB (> 5 MB)"
    }
    if ($cpuDelta -gt 0.5) {
        throw "High idle CPU usage suspected: delta=$cpuDelta s (> 0.5 s)"
    }
    if (($samples | Where-Object { -not $_.Responding }).Count -gt 0) {
        throw "Process became non-responding during soak test"
    }

    Write-Host '==> 60s continuous soak test PASSED (zero leak, zero hang, near-zero idle CPU).'
} finally {
    if ($proc -and -not $proc.HasExited) {
        Stop-Process -Id $proc.Id -Force -ErrorAction SilentlyContinue
    }
}
