# UI smoke test: hover, keyboard navigation and the scroll gesture, driven by messages posted to the
# overlay window only (never global input injection). Uses mc_testwin windows; screenshots optional.
# Usage: scripts\ui-smoke.ps1 [-Shots DIR]
param([string]$Build = "$PSScriptRoot\..\build\Release", [string]$Shots = '')
$ErrorActionPreference = 'Stop'
$Build = (Resolve-Path $Build).Path
Add-Type -TypeDefinition @'
using System; using System.Runtime.InteropServices;
public static class Ov {
    [DllImport("user32.dll", CharSet=CharSet.Unicode)] public static extern IntPtr FindWindow(string c, string n);
    [DllImport("user32.dll")] public static extern bool PostMessage(IntPtr h, uint m, IntPtr w, IntPtr l);
    [DllImport("user32.dll")] public static extern bool GetWindowRect(IntPtr h, out RECT r);
    [StructLayout(LayoutKind.Sequential)] public struct RECT { public int Left, Top, Right, Bottom; }
    [DllImport("user32.dll")] public static extern bool SetProcessDpiAwarenessContext(IntPtr v);
    public static IntPtr XY(int x, int y) { return (IntPtr)((y << 16) | (x & 0xFFFF)); }
}
'@
[Ov]::SetProcessDpiAwarenessContext([IntPtr]-4) | Out-Null  # physical pixels, like the app
function Shot([string]$name) { if ($Shots) { & "$PSScriptRoot\screenshot.ps1" -Out (Join-Path $Shots "$name.png") } }
function Log { Get-Content "$env:LOCALAPPDATA\MissionControl\mc.log" }

$mc = "$Build\MissionControl.exe"
$tw = Start-Process "$Build\mc_testwin.exe" -ArgumentList 4 -PassThru
try {
    Start-Sleep -Milliseconds 1500
    $app = Start-Process $mc -ArgumentList '--show', '--class', 'MCBenchWindow' -PassThru
    Start-Sleep -Milliseconds 1500
    $ov = [Ov]::FindWindow('MissionControlOverlay', [NullString]::Value)  # $null would become "" and match nothing
    $r = New-Object Ov+RECT; [Ov]::GetWindowRect($ov, [ref]$r) | Out-Null
    # Client point for a screen point on the primary monitor (client origin = virtual-screen origin).
    function Client([int]$sx, [int]$sy) { [Ov]::XY($sx - $r.Left, $sy - $r.Top) }

    # Hover: sweep the pointer over the primary screen; the card under it gets the focus ring.
    foreach ($x in 300, 700, 1100) { [Ov]::PostMessage($ov, 0x0200, [IntPtr]0, (Client $x 600)) | Out-Null; Start-Sleep -Milliseconds 120 }
    Start-Sleep -Milliseconds 400; Shot '1-hover'
    # Keyboard: Right, then Down.
    [Ov]::PostMessage($ov, 0x0100, [IntPtr]0x27, [IntPtr]0) | Out-Null; Start-Sleep -Milliseconds 400; Shot '2-key-right'
    [Ov]::PostMessage($ov, 0x0100, [IntPtr]0x28, [IntPtr]0) | Out-Null; Start-Sleep -Milliseconds 400; Shot '3-key-down'

    # Space enlarges the selected card; Esc puts it back and must not close the overview.
    [Ov]::PostMessage($ov, 0x0100, [IntPtr]0x20, [IntPtr]0) | Out-Null; Start-Sleep -Milliseconds 600; Shot '3b-quick-look'
    [Ov]::PostMessage($ov, 0x0100, [IntPtr]0x1B, [IntPtr]0) | Out-Null; Start-Sleep -Milliseconds 600; Shot '3c-quick-look-closed'
    $quick = -not (Log | Select-String 'close: esc')
    Write-Host "Esc in Quick Look -> overview stayed open: $quick"

    # Drag the selected card onto another one: the others make room. Esc puts everything back; a drop keeps it.
    # Presses that hit no card are cancelled (WM_CAPTURECHANGED), never released.
    function Msg([uint32]$m, [int]$x, [int]$y, [int]$wp = 1) { [Ov]::PostMessage($ov, $m, [IntPtr]$wp, (Client $x $y)) | Out-Null; Start-Sleep -Milliseconds 12 }
    function Count([string]$t) { @(Log | Select-String $t -SimpleMatch).Count }
    function Drag-Card([int]$toX, [int]$toY) {
        $before = Count 'drag: start'
        foreach ($y in 400, 550, 700, 850) { foreach ($x in 250, 500, 1000, 1400, 1700) {
            if ([math]::Abs($x - $toX) -lt 300 -and [math]::Abs($y - $toY) -lt 300) { continue }
            Msg 0x0201 $x $y; Msg 0x0200 ($x + 15) $y; Start-Sleep -Milliseconds 50
            if ((Count 'drag: start') -gt $before) {
                foreach ($i in 1..25) { Msg 0x0200 ([int]($x + ($toX - $x) * $i / 25)) ([int]($y + ($toY - $y) * $i / 25)) }
                Start-Sleep -Milliseconds 150
                return
            }
            Msg 0x0215 0 0 0
        } }
        throw 'no card found to drag'
    }
    Drag-Card 1500 450; Shot '3d-making-room'; Start-Sleep -Milliseconds 500; Shot '3e-made-room'
    [Ov]::PostMessage($ov, 0x0100, [IntPtr]0x1B, [IntPtr]0) | Out-Null; Start-Sleep -Milliseconds 600; Shot '3f-drag-cancelled'
    $cancelled = (Count 'rearranged to place') -eq 0
    Drag-Card 1500 450; Msg 0x0202 1500 450 0; Start-Sleep -Milliseconds 700; Shot '3g-rearranged'
    $arranged = (Count 'rearranged to place') -eq 1 -and -not (Log | Select-String 'close:')
    Write-Host "drag cancelled by Esc: $cancelled; dropped on another card -> rearranged, overview open: $arranged"

    # Small, slow scroll then stop: must spring back and stay open.
    foreach ($i in 1..2) { [Ov]::PostMessage($ov, 0x020A, [IntPtr](40 -shl 16), (Client 960 540)) | Out-Null; Start-Sleep -Milliseconds 60 }
    Start-Sleep -Milliseconds 50; Shot '4-scrub-small'
    Start-Sleep -Milliseconds 900
    $stayed = (Log | Select-String 'gesture release' | Select-Object -Last 1) -match 'stay'
    Write-Host "slow small scroll -> stayed open: $stayed"

    # Fast scroll, then back while the cards are on their way to their windows: the overview stays.
    function Scroll([int]$delta, [int]$times) { foreach ($i in 1..$times) { [Ov]::PostMessage($ov, 0x020A, [IntPtr]($delta -shl 16), (Client 960 540)) | Out-Null; Start-Sleep -Milliseconds 16 } }
    Scroll 120 4
    foreach ($i in 1..100) { if (Count 'close: gesture') { break }; Start-Sleep -Milliseconds 5 }
    Scroll -120 2; Shot '4b-pulled-back'
    Start-Sleep -Milliseconds 900; Shot '4c-open-again'
    $pulled = (Count 'reopen: gesture') -eq 1 -and (Log | Select-String 'gesture release' | Select-Object -Last 1) -match 'stay'
    Write-Host "scroll back while closing -> open again: $pulled"

    # Fast scroll: must close with the gesture spring.
    foreach ($i in 1..4) { [Ov]::PostMessage($ov, 0x020A, [IntPtr](120 -shl 16), (Client 960 540)) | Out-Null; Start-Sleep -Milliseconds 16 }
    Shot '5-scrub-fast'
    Start-Sleep -Milliseconds 1200
    $closed = (Count 'close: gesture') -eq 2
    Write-Host "fast scroll -> closed by gesture: $closed"
    if (-not ($cancelled -and $arranged -and $quick -and $stayed -and $pulled -and $closed)) { Write-Warning 'behaviour not as expected' }
} finally {
    Start-Process $mc -ArgumentList '--quit' -Wait
    if (-not $tw.HasExited) { Stop-Process -Id $tw.Id }
}
Log | Select-String 'gesture|close:|transition'
