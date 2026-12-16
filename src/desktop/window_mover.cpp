#include "desktop/window_mover.h"

#include <objbase.h>
#include <servprov.h>
#include <shobjidl.h>
#include <wrl/client.h>

#include <cstring>

#include "desktop/shell_interfaces.h"
#include "diagnostics/log.h"

namespace mc {

using Microsoft::WRL::ComPtr;

namespace {

GUID toGuid(const DesktopId& id) {
    GUID g;
    std::memcpy(&g, id.bytes.data(), sizeof g);
    return g;
}

MoveResult fail(MoveResult r, const char* what, HRESULT hr) {
    log::write("move to desktop: %s, %s (hr=0x%08lX)", r == MoveResult::Refused ? "refused" : "BROKEN", what, static_cast<unsigned long>(hr));
    return r;
}

}  // namespace

bool windowMoveSupported() {
    static const bool ok = [] {
        OSVERSIONINFOW v{sizeof v};
        using Fn = LONG(WINAPI*)(OSVERSIONINFOW*);
        const auto fn = reinterpret_cast<Fn>(GetProcAddress(GetModuleHandleW(L"ntdll.dll"), "RtlGetVersion"));
        return fn && fn(&v) == 0 && v.dwBuildNumber == shell::kAllowedBuild;
    }();
    return ok;
}

MoveResult moveWindowToDesktop(HWND hwnd, const DesktopId& from, const DesktopId& target, const DesktopState& state) {
    if (!windowMoveSupported()) return fail(MoveResult::Broken, "Windows build not on the allow-list", S_OK);
    if (state.current < 0 || state.indexOf(target) < 0) return fail(MoveResult::Refused, "unknown desktop", S_OK);
    const GUID to = toGuid(target), current = toGuid(state.desktops[state.current].id);

    // Public API first: a window that is not on that one desktop (pinned, gone) is none of our business.
    ComPtr<IVirtualDesktopManager> vdm;
    HRESULT hr = CoCreateInstance(CLSID_VirtualDesktopManager, nullptr, CLSCTX_INPROC_SERVER, IID_PPV_ARGS(&vdm));
    if (FAILED(hr)) return fail(MoveResult::Broken, "IVirtualDesktopManager", hr);
    GUID on{};
    hr = vdm->GetWindowDesktopId(hwnd, &on);
    if (FAILED(hr) || on != toGuid(from)) return fail(MoveResult::Refused, "window is not on the desktop it was dragged from", hr);

    ComPtr<IServiceProvider> sp;
    hr = CoCreateInstance(shell::kImmersiveShell, nullptr, CLSCTX_LOCAL_SERVER, IID_PPV_ARGS(&sp));
    if (FAILED(hr)) return fail(MoveResult::Broken, "ImmersiveShell", hr);
    ComPtr<shell::IShellDesktops> desktops;
    hr = sp->QueryService(shell::kManagerInternalService, __uuidof(shell::IShellDesktops), reinterpret_cast<void**>(desktops.GetAddressOf()));
    if (FAILED(hr) || !desktops) return fail(MoveResult::Broken, "desktop manager interface", hr);
    ComPtr<shell::IShellViews> views;
    hr = sp->QueryService(__uuidof(shell::IShellViews), __uuidof(shell::IShellViews), reinterpret_cast<void**>(views.GetAddressOf()));
    if (FAILED(hr) || !views) return fail(MoveResult::Broken, "view collection interface", hr);

    // Canary: these only read. A changed interface layout shows up as a mismatch before the one call that writes.
    UINT count = 0;
    hr = desktops->GetCount(&count);
    if (FAILED(hr) || count != state.desktops.size()) return fail(MoveResult::Broken, "canary GetCount", hr);
    ComPtr<shell::IShellDesktop> desktop;
    GUID id{};
    hr = desktops->GetCurrentDesktop(&desktop);
    if (SUCCEEDED(hr) && desktop) hr = desktop->GetId(&id);
    if (FAILED(hr) || id != current) return fail(MoveResult::Broken, "canary GetCurrentDesktop", hr);
    desktop.Reset();
    id = {};
    hr = desktops->FindDesktop(&to, &desktop);
    if (SUCCEEDED(hr) && desktop) hr = desktop->GetId(&id);
    if (FAILED(hr) || id != to) return fail(MoveResult::Broken, "canary FindDesktop", hr);

    ComPtr<IUnknown> view;
    hr = views->GetViewForHwnd(hwnd, &view);
    if (FAILED(hr) || !view) return fail(MoveResult::Refused, "no view for the window", hr);
    BOOL can = FALSE;
    hr = desktops->CanViewMoveDesktops(view.Get(), &can);
    if (FAILED(hr) || !can) return fail(MoveResult::Refused, "the shell does not allow it for this window", hr);

    hr = desktops->MoveViewToDesktop(view.Get(), desktop.Get());
    if (FAILED(hr)) return fail(MoveResult::Broken, "MoveViewToDesktop", hr);
    for (int i = 0; i < 50; ++i) {  // a success code alone proves nothing
        if (SUCCEEDED(vdm->GetWindowDesktopId(hwnd, &on)) && on == to) {
            log::write("move to desktop: %p moved", static_cast<void*>(hwnd));
            return MoveResult::Moved;
        }
        Sleep(10);
    }
    return fail(IsWindow(hwnd) ? MoveResult::Broken : MoveResult::Refused, "not confirmed", hr);
}

}  // namespace mc
