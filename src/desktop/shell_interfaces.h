#pragma once
// The shell's internal virtual-desktop interfaces: only what moving a window needs (ADR-010). Undocumented: use them
// only behind the allow-list and the canary in window_mover.cpp. IIDs and slot order as published by
// MScholtes/VirtualDesktop and Ciantic/VirtualDesktopAccessor; checked on build 26200.
#include <windows.h>
#include <unknwn.h>

namespace mc::shell {

inline constexpr DWORD kAllowedBuild = 26200;  // add a build only after experiments/desktop-move passes on it
inline constexpr CLSID kImmersiveShell{0xC2F03A33, 0x21F5, 0x47FA, {0xB4, 0xBB, 0x15, 0x63, 0x62, 0xA2, 0xF2, 0x39}};
inline constexpr GUID kManagerInternalService{0xC5E0CDCA, 0x7B6E, 0x41B2, {0x9F, 0xC4, 0xD9, 0x39, 0x75, 0xCC, 0x46, 0x7B}};

// Only the slots we call have a signature. `unused` ones keep the vtable order and must never be called.
#define MC_UNUSED_SLOT(n) virtual void STDMETHODCALLTYPE unused##n() = 0
struct __declspec(uuid("3F07F4BE-B107-441A-AF0F-39D82529072C")) IShellDesktop : IUnknown {
    MC_UNUSED_SLOT(3);  // IsViewVisible
    virtual HRESULT STDMETHODCALLTYPE GetId(GUID* id) = 0;
};
struct __declspec(uuid("1841C6D7-4F9D-42C0-AF41-8747538F10E5")) IShellViews : IUnknown {
    MC_UNUSED_SLOT(3);  // GetViews
    MC_UNUSED_SLOT(4);  // GetViewsByZOrder
    MC_UNUSED_SLOT(5);  // GetViewsByAppUserModelId
    virtual HRESULT STDMETHODCALLTYPE GetViewForHwnd(HWND hwnd, IUnknown** view) = 0;
};
struct __declspec(uuid("53F5CA0B-158F-4124-900C-057158060B27")) IShellDesktops : IUnknown {
    virtual HRESULT STDMETHODCALLTYPE GetCount(UINT* count) = 0;
    virtual HRESULT STDMETHODCALLTYPE MoveViewToDesktop(IUnknown* view, IShellDesktop* desktop) = 0;
    virtual HRESULT STDMETHODCALLTYPE CanViewMoveDesktops(IUnknown* view, BOOL* can) = 0;
    virtual HRESULT STDMETHODCALLTYPE GetCurrentDesktop(IShellDesktop** desktop) = 0;
    MC_UNUSED_SLOT(7);   // GetDesktops
    MC_UNUSED_SLOT(8);   // GetAdjacentDesktop
    MC_UNUSED_SLOT(9);   // SwitchDesktop
    MC_UNUSED_SLOT(10);  // SwitchDesktopAndMoveForegroundView
    MC_UNUSED_SLOT(11);  // CreateDesktop
    MC_UNUSED_SLOT(12);  // MoveDesktop
    MC_UNUSED_SLOT(13);  // RemoveDesktop
    virtual HRESULT STDMETHODCALLTYPE FindDesktop(const GUID* id, IShellDesktop** desktop) = 0;
};
#undef MC_UNUSED_SLOT

}  // namespace mc::shell
