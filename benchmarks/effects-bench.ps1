# Paired Velora Effects performance benchmark (21-PERFORMANCE-STANDARDS.md).
# Measures:
#   1. VeloraLumina.exe idle (Effects OFF) — verifies zero idle CPU / zero extra threads/GPU overhead.
#   2. VeloraLumina.exe active (Effects ON: E01 Winter Snow + E02 Golden Mai @ 60 FPS, and @ 120 FPS) — paired delta vs OFF.
#   3. E04 Sakura (3D tumble, petals settling on the ground) and E07 Rain (water at the bottom with ripples) @ 60 FPS.
#   4. Clean disable (back to OFF) — verifies resource release.
#   5. Event themes (26-EVENT-THEMES.md) picked by hand: Tet eve fireworks, Christmas with 12 Decorate stickers,
#      Mid-Autumn lanterns and moon, Quantum links, Black hole. Skip them with -NoThemes.
# Restores any prior decor.json as well.
# Restores any prior %LOCALAPPDATA%\MissionControl\effects.json afterwards.
param(
    [int]$SampleSeconds = 15,
    [string]$Build = "$PSScriptRoot\..\build\Release",
    [switch]$NoThemes
)
$ErrorActionPreference = 'Stop'
$Build = (Resolve-Path $Build).Path
$mc = Join-Path $Build 'VeloraLumina.exe'
$cores = [Environment]::ProcessorCount
$cfgDir = Join-Path $env:LOCALAPPDATA 'MissionControl'
$cfgPath = Join-Path $cfgDir 'effects.json'
$backupPath = Join-Path $cfgDir 'effects.json.benchbak'
New-Item -ItemType Directory -Force $cfgDir | Out-Null

$hadCfg = Test-Path $cfgPath
if ($hadCfg) { Copy-Item $cfgPath $backupPath -Force }
$decorPath = Join-Path $cfgDir 'decor.json'
$decorBackup = Join-Path $cfgDir 'decor.json.benchbak'
$hadDecor = Test-Path $decorPath
if ($hadDecor) { Copy-Item $decorPath $decorBackup -Force }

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

# Share of the GPU's 3D engine used by the process, summed over its engine instances.
function Get-Gpu3d([int]$procId) {
    try { ((Get-Counter -Counter "\GPU Engine(pid_${procId}_*engtype_3D)\Utilization Percentage" -MaxSamples 1 -ErrorAction Stop).CounterSamples | Measure-Object CookedValue -Sum).Sum }
    catch { $null }
}

function Measure-Scenario([string]$label, [string]$jsonContent) {
    Set-Content -Path $cfgPath -Value $jsonContent -Encoding utf8
    $p = Start-Process $mc -ArgumentList '--no-takeover', '--bench-chrome' -PassThru
    Start-Sleep -Seconds 3  # warmup
    $p.Refresh()
    $t0 = Get-Date
    $cpu0 = $p.TotalProcessorTime.TotalSeconds
    $wsPeak = 0.0; $privPeak = 0.0; $gpuDedPeak = 0.0; $gpuShPeak = 0.0; $gpu3d = @()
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
        $u = Get-Gpu3d $p.Id
        if ($null -ne $u) { $gpu3d += $u }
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
        gpu_3d_pct = if ($gpu3d.Count) { [math]::Round(($gpu3d | Measure-Object -Average).Average, 2) } else { '' }
        handles = $p.HandleCount
        threads = $p.Threads.Count
    }
    Start-Process $mc -ArgumentList '--quit' -Wait
    if (-not $p.WaitForExit(5000)) { Stop-Process -Id $p.Id -Force }
    Start-Sleep -Milliseconds 500
    # Pacing from DWM's own statistics (--bench-chrome, every 5 s). They count the whole display: keep the screen still.
    # Our own frames per monitor (swap chain statistics): [k] = shown k refreshes after the previous one.
    $mon = @{}; $rate = @{}; $work = 0.0; $means = @()
    Select-String -Path (Join-Path $cfgDir 'mc.log') -Pattern 'effects frames: .*loop ([\d.]+) fps.*mean frame work ([\d.]+) ms, longest frame work ([\d.]+) ms; own frames (.*)$' | ForEach-Object {
        $g = $_.Matches[0].Groups; $means += [double]$g[2].Value; $fps = $g[1].Value
        $work = [math]::Max($work, [double]$g[3].Value)
        foreach ($m in [regex]::Matches($g[4].Value, 'm(\d+)@([\d.]+)Hz/(\d+)L? 1:(\d+) 2:(\d+) 3:(\d+) 4:(\d+) 5:(\d+) 6\+:(\d+)')) {
            $k = $m.Groups[1].Value; if (-not $mon[$k]) { $mon[$k] = @(0) * 7; $rate[$k] = 0.0 }
            # frames this monitor should have shown in the 5 s: its paced rate, else the loop's
            $hz = [double]$m.Groups[2].Value; $sync = [int]$m.Groups[3].Value
            $rate[$k] += 5.0 * $(if ($sync -gt 0) { [math]::Min($hz / $sync, [double]$fps) } else { [double]$fps })
            for ($i = 1; $i -le 6; ++$i) { $mon[$k][$i] += [int]$m.Groups[$i + 3].Value }
        }
    }
    $row | Add-Member loop_fps $fps
    $row | Add-Member work_mean_ms $(if ($means.Count) { [math]::Round(($means | Measure-Object -Average).Average, 2) } else { 0 })
    $row | Add-Member work_max_ms $work
    foreach ($k in ($mon.Keys | Sort-Object)) {
        $h = $mon[$k]; $n = ($h | Measure-Object -Sum).Sum
        $mode = if ($n) { (1..6 | Sort-Object { -$h[$_] })[0] } else { 0 }
        # on_beat: share of frames at the usual spacing; anything else is a visible stutter of falling particles.
        # Only frames one present apart in the swap chain's statistics are counted; a laptop panel sometimes updates them
        # only every few frames, so a low share counted makes on_beat unreliable.
        $cov = if ($rate[$k]) { [math]::Round(100.0 * $n / $rate[$k]) } else { 0 }
        $row | Add-Member "m$k" ('{0} frames ({1}% of expected counted{2}), {3}% on beat ({4} refr.), 1:{5} 2:{6} 3:{7} 4:{8} 5:{9} 6+:{10}' -f $n, $cov, $(if ($cov -lt 80) { ': UNRELIABLE' } else { '' }), $(if ($n) { [math]::Round(100.0 * $h[$mode] / $n, 1) } else { 0 }), $mode, $h[1], $h[2], $h[3], $h[4], $h[5], $h[6])
    }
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
    $results += Measure-Scenario 'E01 Snow + E02 Golden Mai (120 FPS)' ($maiJson -replace '"fpsLimit":60', '"fpsLimit":120')
    $sakuraJson = '{"schemaVersion":1,"masterEnabled":true,"fpsLimit":60,"quality":"balanced","pauseOnFullscreen":false,"pauseOnBatterySaver":false,"layers":[{"effectId":"E04","enabled":true,"params":{"density":0.6}}]}'
    $rainJson = '{"schemaVersion":1,"masterEnabled":true,"fpsLimit":60,"quality":"balanced","pauseOnFullscreen":false,"pauseOnBatterySaver":false,"layers":[{"effectId":"E07","enabled":true,"params":{"density":0.6}}]}'
    $results += Measure-Scenario 'E04 Sakura (60 FPS)' $sakuraJson
    $results += Measure-Scenario 'E07 Rain (60 FPS)' $rainJson
    if (-not $NoThemes) {
        $theme = { param($id) '{"schemaVersion":2,"masterEnabled":true,"automationEnabled":false,"manualThemeId":"' + $id + '","fpsLimit":60,"quality":"balanced","pauseOnFullscreen":false,"pauseOnBatterySaver":false,"layers":[]}' }
        $results += Measure-Scenario 'Theme vn-tet-eve: fireworks + peach blossom (60 FPS)' (& $theme 'vn-tet-eve')
        $items = (1..12 | ForEach-Object { '{"id":' + $_ + ',"sprite":' + (79 + ($_ % 7)) + ',"x":' + (0.08 * $_) + ',"y":0.6,"size":110,"angle":' + (30 * $_) + '}' }) -join ','
        Set-Content -Path $decorPath -Value ('{"schemaVersion":1,"scenes":[{"theme":"int-christmas","items":[' + $items + ']}]}') -Encoding utf8
        $results += Measure-Scenario 'Theme int-christmas + 12 stickers (60 FPS)' (& $theme 'int-christmas')
        Remove-Item $decorPath -Force -ErrorAction SilentlyContinue
        $results += Measure-Scenario 'Theme vn-mid-autumn: lanterns + moon (60 FPS)' (& $theme 'vn-mid-autumn')
        $results += Measure-Scenario 'Theme tech-quantum (60 FPS)' (& $theme 'tech-quantum')
        $results += Measure-Scenario 'Theme sky-black-hole (60 FPS)' (& $theme 'sky-black-hole')
    }
    $results | Format-List
} finally {
    if ($hadCfg) {
        Move-Item $backupPath $cfgPath -Force
    } else {
        Remove-Item $cfgPath -Force -ErrorAction SilentlyContinue
    }
    if ($hadDecor) {
        Move-Item $decorBackup $decorPath -Force
    } else {
        Remove-Item $decorPath -Force -ErrorAction SilentlyContinue
    }
}
