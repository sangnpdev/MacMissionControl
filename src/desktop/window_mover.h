#pragma once
// Moves a window of any process to another virtual desktop (ADR-010). Internal shell COM, so: allow-listed builds only,
// a read-only canary against the registry state before every move, and confirmation through the public API after it.
#include <windows.h>

#include "desktop/desktop_state.h"

namespace mc {

enum class MoveResult {
    Moved,
    Refused,  // this window cannot be moved (gone, pinned to all desktops, ...); nothing was changed
    Broken,   // the interfaces do not behave as expected: do not use them again in this session
};

bool windowMoveSupported();  // Windows build on the allow-list

// Blocks on calls into Explorer: never on the UI thread. Needs COM on the calling thread. `from`: the desktop the window
// must be on. `state`: the registry state now.
MoveResult moveWindowToDesktop(HWND hwnd, const DesktopId& from, const DesktopId& target, const DesktopState& state);

}  // namespace mc
