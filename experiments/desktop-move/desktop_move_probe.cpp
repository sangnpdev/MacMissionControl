// Probe for ADR-010: can a window of another process be moved to another virtual desktop through the shell's
// internal COM interfaces, and can a wrong interface layout be detected before anything is changed?
//
//   desktop_move_probe.exe                      read-only: allow-list, interfaces, canary checks
//   desktop_move_probe.exe --move mc_testwin.exe   CHANGES the session for ~15 s: creates one desktop, moves its
//                                               own test windows and a new Calculator there and back, removes only
//                                               the desktop it created (after checking its id)
//
// Interface facts (IIDs, slot order) come from MScholtes/VirtualDesktop (VirtualDesktop11-24H2.cs) and
// Ciantic/VirtualDesktopAccessor (interfaces.rs), which agree. No code was copied.
#include <windows.h>
#include <dwmapi.h>
#include <objbase.h>
#include <servprov.h>
#include <shellapi.h>
#include <shobjidl.h>
#include <wrl/client.h>

#include <algorithm>
#include <cstdio>
#include <cstring>
#include <string>
#include <vector>

#include "desktop/shell_interfaces.h"
#include "desktop/virtual_desktop_provider.h"
#include "diagnostics/log.h"

using Microsoft::WRL::ComPtr;
using namespace mc;
using namespace mc::shell;

namespace {

int g_failed = 0;
bool check(bool ok, const char* what, HRESULT hr = S_OK) {
    if (FAILED(hr)) std::printf("  [%s] %s (hr=0x%08lX)\n", ok ? " ok " : "FAIL", what, static_cast<unsigned long>(hr));
    else std::printf("  [%s] %s\n", ok ? " ok " : "FAIL", what);
    g_failed += !ok;
    return ok;
}

double nowMs() {
    LARGE_INTEGER f, c;
    QueryPerformanceFrequency(&f);
    QueryPerformanceCounter(&c);
    return double(c.QuadPart) * 1000.0 / double(f.QuadPart);
}

void pump(DWORD ms) {
    const ULONGLONG end = GetTickCount64() + ms;
    for (ULONGLONG now; (now = GetTickCount64()) < end;) {
        MsgWaitForMultipleObjects(0, nullptr, FALSE, DWORD(end - now), QS_ALLINPUT);
        MSG msg;
        while (PeekMessageW(&msg, nullptr, 0, 0, PM_REMOVE)) DispatchMessageW(&msg);
    }
}
template <class Pred>
double waitFor(Pred pred, double timeoutMs = 4000) {  // elapsed ms, -1 on timeout
    const double start = nowMs();
    while (!pred()) {
        if (nowMs() - start > timeoutMs) return -1;
        pump(5);
    }
    return nowMs() - start;
}

struct Build { DWORD number = 0, revision = 0; };
Build windowsBuild() {
    Build b;
    OSVERSIONINFOW v{sizeof v};
    using Fn = LONG(WINAPI*)(OSVERSIONINFOW*);
    if (auto fn = reinterpret_cast<Fn>(GetProcAddress(GetModuleHandleW(L"ntdll.dll"), "RtlGetVersion")); fn && fn(&v) == 0) b.number = v.dwBuildNumber;
    DWORD size = sizeof b.revision;
    RegGetValueW(HKEY_LOCAL_MACHINE, L"SOFTWARE\\Microsoft\\Windows NT\\CurrentVersion", L"UBR", RRF_RT_REG_DWORD, nullptr, &b.revision, &size);
    return b;
}

GUID toGuid(const DesktopId& id) { GUID g; std::memcpy(&g, id.bytes.data(), sizeof g); return g; }
DWORD explorerPid() { DWORD pid = 0; GetWindowThreadProcessId(GetShellWindow(), &pid); return pid; }
DWORD cloaked(HWND h) { DWORD c = 0; DwmGetWindowAttribute(h, DWMWA_CLOAKED, &c, sizeof c); return c; }

struct Shell {
    ComPtr<IShellDesktops> desktops;
    ComPtr<IShellViews> views;
};

// Everything here only reads. A shifted vtable or a changed meaning shows up as a mismatch with the registry,
// before the one call that changes something.
bool openAndVerify(const VirtualDesktopProvider& registry, Shell& out) {
    ComPtr<IServiceProvider> sp;
    HRESULT hr = CoCreateInstance(kImmersiveShell, nullptr, CLSCTX_LOCAL_SERVER, IID_PPV_ARGS(&sp));
    if (!check(SUCCEEDED(hr), "ImmersiveShell", hr)) return false;
    hr = sp->QueryService(kManagerInternalService, __uuidof(IShellDesktops), reinterpret_cast<void**>(out.desktops.ReleaseAndGetAddressOf()));
    if (!check(SUCCEEDED(hr) && out.desktops, "desktop manager interface", hr)) return false;
    hr = sp->QueryService(__uuidof(IShellViews), __uuidof(IShellViews), reinterpret_cast<void**>(out.views.ReleaseAndGetAddressOf()));
    if (!check(SUCCEEDED(hr) && out.views, "view collection interface", hr)) return false;

    const auto state = registry.read();
    if (!check(state && state->current >= 0, "registry desktop state")) return false;
    UINT count = 0;
    hr = out.desktops->GetCount(&count);
    if (!check(SUCCEEDED(hr) && count == state->desktops.size(), "canary: GetCount matches the registry", hr)) return false;
    ComPtr<IShellDesktop> cur;
    hr = out.desktops->GetCurrentDesktop(&cur);
    GUID id{};
    if (SUCCEEDED(hr) && cur) hr = cur->GetId(&id);
    if (!check(SUCCEEDED(hr) && cur && id == toGuid(state->desktops[state->current].id), "canary: GetCurrentDesktop matches the registry", hr)) return false;
    for (const auto& d : state->desktops) {
        ComPtr<IShellDesktop> found;
        const GUID want = toGuid(d.id);
        GUID got{};
        hr = out.desktops->FindDesktop(&want, &found);
        if (SUCCEEDED(hr) && found) hr = found->GetId(&got);
        if (!check(SUCCEEDED(hr) && found && got == want, "canary: FindDesktop round trip", hr)) return false;
    }
    return true;
}

bool switchTo(VirtualDesktopProvider& p, const DesktopId& target) {
    for (int guard = 0; guard < 20; ++guard) {
        const auto s = p.read();
        if (!s || s->indexOf(target) < 0 || s->current < 0) return false;
        const int steps = switchSteps(s->current, s->indexOf(target));
        if (steps == 0) return true;
        const int from = s->current;
        if (!p.step(steps > 0 ? 1 : -1)) return false;
        if (waitFor([&] { const auto n = p.read(); return n && n->current != from; }) < 0) return false;
        pump(300);
    }
    return false;
}

// Moves and confirms through the documented IVirtualDesktopManager: S_OK alone proves nothing.
bool moveAndConfirm(const Shell& sh, IVirtualDesktopManager* vdm, HWND h, const GUID& target, bool expectCloaked, const char* what) {
    ComPtr<IUnknown> view;
    HRESULT hr = sh.views->GetViewForHwnd(h, &view);
    if (!check(SUCCEEDED(hr) && view, "GetViewForHwnd", hr)) return false;
    BOOL can = FALSE;
    hr = sh.desktops->CanViewMoveDesktops(view.Get(), &can);
    if (!check(SUCCEEDED(hr) && can, "CanViewMoveDesktops", hr)) return false;
    ComPtr<IShellDesktop> desktop;
    hr = sh.desktops->FindDesktop(&target, &desktop);
    if (!check(SUCCEEDED(hr) && desktop, "FindDesktop(target)", hr)) return false;
    const double t0 = nowMs();
    hr = sh.desktops->MoveViewToDesktop(view.Get(), desktop.Get());
    const double call = nowMs() - t0;
    const double landed = waitFor([&] { GUID g{}; return SUCCEEDED(vdm->GetWindowDesktopId(h, &g)) && g == target; });
    const double shown = waitFor([&] { return (cloaked(h) != 0) == expectCloaked; });
    std::printf("  %s: call %.1f ms, desktop id confirmed +%.1f ms, cloak state +%.1f ms\n", what, call, landed, shown);
    return check(SUCCEEDED(hr) && landed >= 0 && shown >= 0, what, hr);
}

// A window with an owned dialog: does the dialog travel with its owner?
void ownedDialog(const Shell& sh, IVirtualDesktopManager* vdm, const GUID& there, const GUID& here) {
    std::printf(" window with an owned dialog\n");
    const HWND owner = CreateWindowExW(0, L"STATIC", L"Probe owner", WS_OVERLAPPEDWINDOW | WS_VISIBLE, 200, 200, 500, 350, nullptr, nullptr, nullptr, nullptr);
    const HWND dialog = CreateWindowExW(0, L"STATIC", L"Probe dialog", WS_POPUP | WS_CAPTION | WS_VISIBLE, 300, 300, 250, 150, owner, nullptr, nullptr, nullptr);
    pump(1500);
    if (moveAndConfirm(sh, vdm, owner, there, true, "to the other desktop")) {
        check(waitFor([&] { return cloaked(dialog) != 0; }, 1000) >= 0, "the dialog went with it");
        moveAndConfirm(sh, vdm, owner, here, false, "and back");
        check(waitFor([&] { return cloaked(dialog) == 0; }, 1000) >= 0, "the dialog came back");
    }
    DestroyWindow(owner);  // destroys the dialog too
}

// A packaged app: starts Calculator and only ever touches the frame window that appeared because of it.
void packagedApp(const Shell& sh, IVirtualDesktopManager* vdm, const GUID& there, const GUID& here) {
    std::printf(" packaged app (Calculator)\n");
    auto frames = [] {
        std::vector<HWND> v;
        for (HWND h = nullptr; (h = FindWindowExW(nullptr, h, L"ApplicationFrameWindow", nullptr));) v.push_back(h);
        return v;
    };
    const auto before = frames();
    HWND calc = nullptr;
    ShellExecuteW(nullptr, L"open", L"calc.exe", nullptr, nullptr, SW_SHOWNOACTIVATE);
    waitFor([&] {
        for (HWND h : frames())
            if (std::find(before.begin(), before.end(), h) == before.end() && IsWindowVisible(h) && !cloaked(h)) calc = h;
        return calc != nullptr;
    }, 10000);
    if (!calc) { std::printf("  SKIP: no new Calculator window\n"); return; }
    pump(1500);
    if (moveAndConfirm(sh, vdm, calc, there, true, "to the other desktop")) moveAndConfirm(sh, vdm, calc, here, false, "and back");
    PostMessageW(calc, WM_CLOSE, 0, 0);
    pump(500);
}

void liveMove(VirtualDesktopProvider& p, const std::wstring& testwin) {
    const auto start = p.read();
    const DesktopId home = start->desktops[start->current].id;
    const DWORD explorer = explorerPid();
    ComPtr<IVirtualDesktopManager> vdm;
    if (!check(SUCCEEDED(CoCreateInstance(CLSID_VirtualDesktopManager, nullptr, CLSCTX_INPROC_SERVER, IID_PPV_ARGS(&vdm))), "public IVirtualDesktopManager")) return;

    STARTUPINFOW si{sizeof si};
    PROCESS_INFORMATION pi{};
    std::wstring cmd = L"\"" + testwin + L"\" 3";
    if (!check(CreateProcessW(nullptr, cmd.data(), nullptr, nullptr, FALSE, 0, nullptr, nullptr, &si, &pi) != FALSE, "start mc_testwin")) return;
    WaitForInputIdle(pi.hProcess, 5000);
    pump(1500);  // the shell cloaks and adopts new windows for a while
    std::vector<HWND> wins;
    for (HWND h = nullptr; (h = FindWindowExW(nullptr, h, L"MCBenchWindow", nullptr));) {
        DWORD pid = 0;
        GetWindowThreadProcessId(h, &pid);
        if (pid == pi.dwProcessId) wins.push_back(h);  // only our own child process
    }

    DesktopId created{};
    if (check(wins.size() == 3, "three test windows") && check(p.create(), "create a temporary desktop")) {
        const double ms = waitFor([&] {
            const auto s = p.read();
            if (!s || s->current < 0 || s->desktops.size() != start->desktops.size() + 1) return false;
            created = s->desktops[s->current].id;
            return start->indexOf(created) < 0;
        });
        if (ms < 0) created = {};
        pump(400);
        Shell sh;
        // The canary again, now with two or more desktops: this is the state a real move would run in.
        if (check(ms >= 0, "temporary desktop is there") && check(switchTo(p, home), "back on the home desktop") && openAndVerify(p, sh)) {
            const GUID there = toGuid(created), here = toGuid(home);
            const HRESULT pub = vdm->MoveWindowToDesktop(wins[0], there);
            std::printf("  public MoveWindowToDesktop on another process's window: hr=0x%08lX\n", static_cast<unsigned long>(pub));
            ShowWindowAsync(wins[1], SW_SHOWMINNOACTIVE);
            ShowWindowAsync(wins[2], SW_SHOWMAXIMIZED);
            pump(600);
            const char* names[] = {"normal window", "minimized window", "maximized window"};
            for (int i = 0; i < 3; ++i) {
                std::printf(" %s\n", names[i]);
                if (!moveAndConfirm(sh, vdm.Get(), wins[i], there, true, "to the other desktop")) continue;
                const auto s = p.read();
                check(s && s->current >= 0 && s->desktops[s->current].id == home, "the user stayed on the home desktop");
                moveAndConfirm(sh, vdm.Get(), wins[i], here, false, "and back");
                check(i != 1 || IsIconic(wins[i]), "minimized state kept");
                check(i != 2 || IsZoomed(wins[i]), "maximized state kept");
            }
            ownedDialog(sh, vdm.Get(), there, here);
            packagedApp(sh, vdm.Get(), there, here);
            // The window dies between planning and the move: must fail cleanly.
            ComPtr<IUnknown> view;
            const HRESULT gone = sh.views->GetViewForHwnd(reinterpret_cast<HWND>(0x7FFFFFF0), &view);
            check(FAILED(gone) && !view, "a dead HWND is refused", gone);
        }
    }

    TerminateProcess(pi.hProcess, 0);  // our own child
    CloseHandle(pi.hThread);
    CloseHandle(pi.hProcess);
    pump(300);
    if (!created.isNull()) {
        const bool there = switchTo(p, created);
        const auto s = p.read();
        // Never remove a desktop we did not create.
        if (there && s && s->current >= 0 && s->desktops[s->current].id == created && start->indexOf(created) < 0) {
            p.removeCurrent();
            check(waitFor([&] { const auto n = p.read(); return n && n->indexOf(created) < 0; }) >= 0, "temporary desktop removed");
            pump(400);
        } else check(false, "temporary desktop NOT removed: close it by hand in Task View");
    }
    check(switchTo(p, home), "back on the home desktop");
    const auto end = p.read();
    check(end && end->desktops.size() == start->desktops.size(), "desktop count restored");
    check(explorerPid() == explorer, "Explorer did not restart");
}

}  // namespace

int wmain(int argc, wchar_t** argv) {
    SetProcessDpiAwarenessContext(DPI_AWARENESS_CONTEXT_PER_MONITOR_AWARE_V2);
    if (FAILED(CoInitializeEx(nullptr, COINIT_APARTMENTTHREADED))) return 2;
    {
        const Build b = windowsBuild();
        std::printf("Windows build %lu.%lu\n", b.number, b.revision);
        VirtualDesktopProvider p;
        Shell sh;
        const bool allowed = check(b.number == kAllowedBuild, "build is on the allow-list (26200)");
        if (allowed && check(p.init(), "registry provider") && openAndVerify(p, sh) && argc > 2 && std::wstring(argv[1]) == L"--move") liveMove(p, argv[2]);
    }
    CoUninitialize();
    std::printf("%d failed check(s)\n", g_failed);
    return g_failed ? 1 : 0;
}
