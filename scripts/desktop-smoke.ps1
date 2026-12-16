# Live smoke test of desktop switching inside the overview. CHANGES the session for ~10 s:
# creates one virtual desktop, switches between it and the original, then removes ONLY that desktop
# (after checking its id) and verifies the registry matches the starting state.
# Usage: scripts\desktop-smoke.ps1 [-Shots DIR]   (screenshots of the primary screen go to DIR)
param([string]$Build = "$PSScriptRoot\..\build\Release", [string]$Shots = '')
$ErrorActionPreference = 'Stop'
$Build = (Resolve-Path $Build).Path
$key = 'HKCU:\Software\Microsoft\Windows\CurrentVersion\Explorer\VirtualDesktops'
Add-Type -TypeDefinition @'
using System.Runtime.InteropServices;
public static class Kb {
    [DllImport("user32.dll", CharSet=CharSet.Unicode)] public static extern System.IntPtr FindWindow(string c, string n);
    [DllImport("user32.dll")] public static extern bool PostMessage(System.IntPtr h, uint m, System.IntPtr w, System.IntPtr l);
    [DllImport("user32.dll")] public static extern bool IsWindowVisible(System.IntPtr h);
    [DllImport("user32.dll")] public static extern bool SetProcessDpiAwarenessContext(System.IntPtr v);
    [DllImport("user32.dll")] public static extern int GetSystemMetrics(int i);
    [DllImport("user32.dll")] public static extern uint GetDpiForSystem();
    [DllImport("user32.dll")] static extern void keybd_event(byte vk, byte scan, uint flags, System.UIntPtr extra);
    public static void Chord(byte key, bool extended) {
        const uint UP = 2, EXT = 1;
        keybd_event(0x11, 0, 0, System.UIntPtr.Zero);          // Ctrl
        keybd_event(0x5B, 0, EXT, System.UIntPtr.Zero);        // LWin
        keybd_event(key, 0, extended ? EXT : 0, System.UIntPtr.Zero);
        keybd_event(key, 0, (extended ? EXT : 0) | UP, System.UIntPtr.Zero);
        keybd_event(0x5B, 0, EXT | UP, System.UIntPtr.Zero);
        keybd_event(0x11, 0, UP, System.UIntPtr.Zero);
    }
}
'@

function Get-Desktops {
    $p = Get-ItemProperty $key
    $ids = @(); $raw = $p.VirtualDesktopIDs
    for ($i = 0; $i -lt $raw.Length; $i += 16) { $ids += [BitConverter]::ToString($raw, $i, 16) }
    [pscustomobject]@{ Ids = $ids; Current = [BitConverter]::ToString($p.CurrentVirtualDesktop) }
}
function Wait-Desktop([scriptblock]$cond, [int]$ms = 4000) {
    $sw = [Diagnostics.Stopwatch]::StartNew()
    while ($sw.ElapsedMilliseconds -lt $ms) { $d = Get-Desktops; if (& $cond $d) { return $d }; Start-Sleep -Milliseconds 50 }
    throw "timeout waiting for desktop state"
}
# Center of a strip tile (index = count: the "+" button) in overlay client coordinates; same arithmetic as layoutStrip (src/ui/layout.cpp).
# shortcut: assumes the tiles fit without shrinking, mirror that branch to run with a dozen desktops or more.
[Kb]::SetProcessDpiAwarenessContext([IntPtr]-4) | Out-Null  # physical pixels, like the app
Add-Type -AssemblyName System.Windows.Forms
function Get-TileCenter([int]$index, [int]$count) {
    $scr = [Windows.Forms.Screen]::PrimaryScreen; $w = $scr.WorkingArea; $k = [Kb]::GetDpiForSystem() / 96
    $h = [math]::Min([math]::Max($w.Height * 0.13, 90 * $k), 190 * $k)
    $tileH = $h - 2 * 12 * $k - 22 * $k; $tileW = $tileH * $scr.Bounds.Width / $scr.Bounds.Height; $gap = 18 * $k
    $left = $w.Left + $w.Width / 2 - ($count * $tileW + 0.6 * $tileH + $gap * $count) / 2
    $half = $(if ($index -eq $count) { 0.3 * $tileH } else { $tileW / 2 })
    @{ X = [int]($left + $index * ($tileW + $gap) + $half) - [Kb]::GetSystemMetrics(76)   # SM_XVIRTUALSCREEN
       Y = [int]($w.Top + 12 * $k + $tileH / 2) - [Kb]::GetSystemMetrics(77) }
}
function Shot([string]$name) { if ($Shots) { & "$PSScriptRoot\screenshot.ps1" -Out (Join-Path $Shots "$name.png") } }

$start = Get-Desktops
$home_ = $start.Current
Write-Host "start: $($start.Ids.Count) desktop(s)"
$mc = "$Build\MissionControl.exe"; $procs = @()
try {
    $procs += Start-Process "$Build\mc_testwin.exe" -ArgumentList 3 -PassThru
    Start-Sleep -Milliseconds 1500
    $app = Start-Process $mc -ArgumentList '--show', '--class', 'MCBenchWindow' -PassThru
    Start-Sleep -Milliseconds 1500
    Shot '1-open'

    Start-Process $mc -ArgumentList '--desktop', 'new' -Wait
    Start-Sleep -Milliseconds 150; Shot '2-sliding-to-new'
    $d = Wait-Desktop { param($d) $d.Ids.Count -eq $start.Ids.Count + 1 -and $start.Ids -notcontains $d.Current }
    $created = $d.Current
    Start-Sleep -Milliseconds 1000; Shot '3-new-empty'

    $procs += Start-Process "$Build\mc_testwin.exe" -ArgumentList 2 -PassThru   # opens on the new desktop
    Start-Sleep -Milliseconds 1500; Shot '4-new-with-windows'

    Start-Process $mc -ArgumentList '--desktop', ([array]::IndexOf($d.Ids, $home_) + 1) -Wait
    Start-Sleep -Milliseconds 150; Shot '5-sliding-home'
    Wait-Desktop { param($d) $d.Current -eq $home_ } | Out-Null
    Start-Sleep -Milliseconds 1000; Shot '6-home'
    Write-Host 'overview switched to the new desktop and back'

    # Drag a card: released outside the strip it goes back, released on the other desktop's tile its window moves there.
    # --class limits the overview to our own test windows. A press that hits no card is cancelled, never released.
    $ov = [Kb]::FindWindow('MissionControlOverlay', [NullString]::Value)
    function Mouse([uint32]$m, [int]$x, [int]$y, [int]$buttons = 1) {
        [Kb]::PostMessage($ov, $m, [IntPtr]$buttons, [IntPtr](($y -shl 16) -bor ($x -band 0xFFFF))) | Out-Null; Start-Sleep -Milliseconds 15
    }
    function LogCount([string]$text) { @(Get-Content "$env:LOCALAPPDATA\MissionControl\mc.log" | Select-String $text -SimpleMatch).Count }
    $tile = Get-TileCenter ([array]::IndexOf($d.Ids, $created)) $d.Ids.Count
    $ox = [Kb]::GetSystemMetrics(76); $oy = [Kb]::GetSystemMetrics(77); $work = [Windows.Forms.Screen]::PrimaryScreen.WorkingArea
    function Start-Drag {
        $before = LogCount 'drag: start'
        foreach ($fy in 0.35, 0.5, 0.65, 0.8) { foreach ($fx in 0.15, 0.3, 0.5, 0.7, 0.85) {
            $x = [int]($work.Left + $work.Width * $fx) - $ox; $y = [int]($work.Top + $work.Height * $fy) - $oy
            Mouse 0x0201 $x $y; Mouse 0x0200 ($x + 30) ($y + 5); Start-Sleep -Milliseconds 60
            if ((LogCount 'drag: start') -gt $before) { return @{ X = $x; Y = $y } }
            Mouse 0x0215 0 0 0   # WM_CAPTURECHANGED: cancel
        } }
        throw 'no card found to drag'
    }
    $p = Start-Drag
    Mouse 0x0202 ($p.X + 60) ($p.Y + 20) 0; Start-Sleep -Milliseconds 700; Shot '6a-drag-cancelled'
    if (LogCount 'drag: drop') { throw 'a drop outside the strip moved something' }
    $p = Start-Drag
    foreach ($i in 1..12) { Mouse 0x0200 ([int]($p.X + ($tile.X - $p.X) * $i / 12)) ([int]($p.Y + ($tile.Y - $p.Y) * $i / 12)) }
    Start-Sleep -Milliseconds 150; Shot '6b-drag-over-tile'
    Mouse 0x0202 $tile.X $tile.Y 0; Start-Sleep -Milliseconds 1200; Shot '6c-dropped'
    $moved = (LogCount 'move to desktop:') -eq 1 -and (LogCount ' moved') -ge 1 -and [Kb]::IsWindowVisible($ov) -and (Get-Desktops).Current -eq $home_
    Write-Host "drag to the other desktop -> window moved, overview open, same desktop: $moved"
    if (-not $moved) { Write-Warning 'dragging a window to a desktop did not work' }

    # Released on "+": a new desktop with that window, and the user is back where they were.
    $plus = Get-TileCenter $d.Ids.Count $d.Ids.Count
    $p = Start-Drag
    foreach ($i in 1..12) { Mouse 0x0200 ([int]($p.X + ($plus.X - $p.X) * $i / 12)) ([int]($p.Y + ($plus.Y - $p.Y) * $i / 12)) }
    Start-Sleep -Milliseconds 150; Shot '6d-drag-over-plus'
    Mouse 0x0202 $plus.X $plus.Y 0
    $idsBefore = $d.Ids   # not $d inside the block: Wait-Desktop has its own $d
    $n = Wait-Desktop { param($n) $n.Ids.Count -eq $idsBefore.Count + 1 }
    $created2 = $n.Ids | Where-Object { $idsBefore -notcontains $_ }
    Start-Sleep -Milliseconds 400; Shot '6e-in-between'
    Wait-Desktop { param($n) $n.Current -eq $home_ } | Out-Null
    Start-Sleep -Milliseconds 1200; Shot '6f-dropped-on-plus'
    $ok = (LogCount ' moved') -eq 2 -and [Kb]::IsWindowVisible($ov) -and (Get-Desktops).Current -eq $home_
    Write-Host "drag to + -> new desktop with the window, overview open, same desktop: $ok"
    if (-not $ok) { Write-Warning 'dragging a window to + did not work' }
    $d = Get-Desktops; $tile = Get-TileCenter ([array]::IndexOf($d.Ids, $created)) $d.Ids.Count

    # A click on a desktop tile goes there and leaves the overview. Posted to the overlay only.
    [Kb]::PostMessage($ov, 0x0202, [IntPtr]0, [IntPtr](($tile.Y -shl 16) -bor ($tile.X -band 0xFFFF))) | Out-Null
    Wait-Desktop { param($d) $d.Current -eq $created } | Out-Null
    Start-Sleep -Milliseconds 1500; Shot '7-tile-click'
    $left = (Get-Content "$env:LOCALAPPDATA\MissionControl\mc.log" | Select-String 'close: desktop').Count -eq 1 -and -not [Kb]::IsWindowVisible($ov)
    Write-Host "tile click -> on that desktop, overview closed: $left; still there: $((Get-Desktops).Current -eq $created)"
    if (-not $left) { Write-Warning 'the overview did not close after the tile click' }
} finally {
    Start-Process $mc -ArgumentList '--quit' -Wait
    $procs | ForEach-Object { if (-not $_.HasExited) { Stop-Process -Id $_.Id } }
    Start-Sleep -Milliseconds 500
    # Remove only the desktops this script created.
    foreach ($created in @($created2, $created | Where-Object { $_ })) {
        for ($guard = 0; $guard -lt 10 -and (Get-Desktops).Current -ne $created; $guard++) {
            $d = Get-Desktops
            $right = [array]::IndexOf($d.Ids, $created) -gt [array]::IndexOf($d.Ids, $d.Current)
            [Kb]::Chord($(if ($right) { 0x27 } else { 0x25 }), $true)
            Start-Sleep -Milliseconds 600
        }
        if ((Get-Desktops).Current -eq $created) {
            [Kb]::Chord(0x73, $false)   # Ctrl+Win+F4 closes the current (created) desktop
            Wait-Desktop { param($d) $d.Ids -notcontains $created } | Out-Null
        } else { Write-Warning "could not reach the created desktop; remove it by hand" }
    }
    for ($guard = 0; $guard -lt 10 -and (Get-Desktops).Current -ne $home_; $guard++) {
        $d = Get-Desktops
        $right = [array]::IndexOf($d.Ids, $home_) -gt [array]::IndexOf($d.Ids, $d.Current)
        [Kb]::Chord($(if ($right) { 0x27 } else { 0x25 }), $true)
        Start-Sleep -Milliseconds 600
    }
    $end = Get-Desktops
    $same = ($end.Ids -join ',') -eq ($start.Ids -join ',') -and $end.Current -eq $home_
    Write-Host "end: $($end.Ids.Count) desktop(s), state restored: $same"
    if (-not $same) { Write-Warning 'desktop state differs from the start' }
}
