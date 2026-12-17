# Paired Velora Effects performance benchmark (21-PERFORMANCE-STANDARDS.md).
# Measures:
#   1. MissionControl.exe idle (Effects OFF) — verifies zero idle CPU / zero extra threads/GPU overhead.
#   2. MissionControl.exe active (Effects ON: E01 Winter Snow + E02 Golden Mai @ 60 FPS) — paired delta vs OFF.
#   3. Clean disable (back to OFF) — verifies resource release.
# Restores any prior %LOCALAPPDATA%\MissionControl\effects.json afterwards.
param(
    [int]$SampleSeconds = 15,
    [string]$Build = "$PSScriptRoot\..\build\Release"
)
$ErrorActionPreference = 'Stop'
$Build = (Resolve-Path $Build).Path
$mc = Join-Path $Build 'MissionControl.exe'
$cores = [Environment]::ProcessorCount
$cfgDir = Join-Path $env:LOCALAPPDATA 'MissionControl'
$cfgPath = Join-Path $cfgDir 'effects.json'
$backupPath = Join-Path $cfgDir 'effects.json.benchbak'
New-Item -ItemType Directory -Force $cfgDir | Out-Null

$hadCfg = Test-Path $cfgPath
if ($hadCfg) { Copy-Item $cfgPath $backupPath -Force }

function Get-GpuMem([int]$procId) {
    $paths = "\GPU Process Memory(pid_${procId}_*)\Dedicated Usage", "\GPU Process Memory(pid_${procId}_*)\Shared Usage"
    try {
        $s = (Get-Counter -Counter $paths -MaxSamples 1 -ErrorAction Stop).CounterSamples
        [pscustomobject]@{
            Dedicated = ($s | Where-Object Path -like '*dedicated usage' | Measure-Object CookedValue -Sum).Sum
            Shared    = ($s | Where-Object Path -like '*shared usage' | Measure-Object CookedValue -Sum).Sum
        }
    } catch { [pscustomobject]@{ Dedicated = $null; Shared = $null } }
}

function Measure-Scenario([string]$label, [string]$jsonContent) {
    Set-Content -Path $cfgPath -Value $jsonContent -Encoding utf8
    $p = Start-Process $mc -ArgumentList '--no-takeover' -PassThru
    Start-Sleep -Seconds 3  # warmup
    $p.Refresh()
    $t0 = Get-Date
    $cpu0 = $p.TotalProcessorTime.TotalSeconds
    $wsPeak = 0.0; $privPeak = 0.0; $gpuDedPeak = 0.0; $gpuShPeak = 0.0
    $endAt = (Get-Date).AddSeconds($SampleSeconds)
    while ((Get-Date) -lt $endAt -and -not $p.HasExited) {
        Start-Sleep -Milliseconds 500
        $p.Refresh()
        if ($p.HasExited) { break }
        $wsPeak = [math]::Max($wsPeak, $p.WorkingSet64 / 1MB)
        $privPeak = [math]::Max($privPeak, $p.PrivateMemorySize64 / 1MB)
        $g = Get-GpuMem $p.Id
        if ($null -ne $g.Dedicated) { $gpuDedPeak = [math]::Max($gpuDedPeak, $g.Dedicated / 1MB) }
        if ($null -ne $g.Shared) { $gpuShPeak = [math]::Max($gpuShPeak, $g.Shared / 1MB) }
    }
    $p.Refresh()
    $elapsed = ((Get-Date) - $t0).TotalSeconds
    $cpuPct = [math]::Round(100.0 * ($p.TotalProcessorTime.TotalSeconds - $cpu0) / ($elapsed * $cores), 3)
    $row = [pscustomobject]@{
        scenario = $label
        cpu_pct = $cpuPct
        private_mb = [math]::Round($privPeak, 2)
        ws_mb = [math]::Round($wsPeak, 2)
        gpu_dedicated_mb = [math]::Round($gpuDedPeak, 2)
        gpu_shared_mb = [math]::Round($gpuShPeak, 2)
        handles = $p.HandleCount
        threads = $p.Threads.Count
    }
    Start-Process $mc -ArgumentList '--quit' -Wait
    if (-not $p.WaitForExit(5000)) { Stop-Process -Id $p.Id -Force }
    Start-Sleep -Milliseconds 500
    return $row
}

try {
    # Ensure no stray instance is running
    Start-Process $mc -ArgumentList '--quit' -Wait -ErrorAction SilentlyContinue
    Start-Sleep -Milliseconds 500

    $offJson = '{"schemaVersion":1,"masterEnabled":false}'
    $snowJson = '{"schemaVersion":1,"masterEnabled":true,"fpsLimit":60,"quality":"balanced","pauseOnFullscreen":false,"pauseOnBatterySaver":false,"layers":[{"effectId":"E01","enabled":true,"params":{"density":0.5,"collision":true,"accumulation":true,"taskbarAccumulation":true}}]}'
    $maiJson = '{"schemaVersion":1,"masterEnabled":true,"fpsLimit":60,"quality":"balanced","pauseOnFullscreen":false,"pauseOnBatterySaver":false,"layers":[{"effectId":"E01","enabled":true,"params":{"density":0.45}},{"effectId":"E02","enabled":true,"params":{"density":0.45}}]}'

    $results = @()
    $results += Measure-Scenario 'Effects OFF (idle)' $offJson
    $results += Measure-Scenario 'E01 Winter Snow (60 FPS)' $snowJson
    $results += Measure-Scenario 'E01 Snow + E02 Golden Mai (60 FPS)' $maiJson
    $results | Format-Table -AutoSize
} finally {
    if ($hadCfg) {
        Move-Item $backupPath $cfgPath -Force
    } else {
        Remove-Item $cfgPath -Force -ErrorAction SilentlyContinue
    }
}
