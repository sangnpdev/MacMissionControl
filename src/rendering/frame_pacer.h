#pragma once
// requestAnimationFrame for the layered chrome windows (tiling menu, traffic lights). A SetTimer tick follows the
// system tick (~15.6 ms, ~64 Hz) and is out of phase with the display; this posts `kMsgFrame` once per compositor
// frame instead. One helper thread for the whole app, blocked on an event while nobody asked for a frame: no idle work.
// The thread only waits for the compositor clock and posts; all drawing stays on the UI thread.
#include <windows.h>

namespace mc::frame_pacer {

constexpr UINT kMsgFrame = WM_APP + 46;

// UI thread. Posts kMsgFrame to `w` at the next compositor frame, once (re-request from the handler to keep going).
void request(HWND w);

// `--bench-chrome`: count the frames DWM showed during each burst of chrome animation and log them (mc.log).
// Read by the effects worker as well.
void setMeasure(bool on);
bool measuring();

}  // namespace mc::frame_pacer
