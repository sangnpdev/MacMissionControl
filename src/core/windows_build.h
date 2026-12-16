#pragma once
#include <windows.h>

namespace mc {

// Real Windows build number, 0 when unknown. For the allow-lists of undocumented APIs (ADR-010, ADR-011).
inline DWORD windowsBuild() {
    static const DWORD build = []() -> DWORD {
        OSVERSIONINFOW v{sizeof v};
        using Fn = LONG(WINAPI*)(OSVERSIONINFOW*);
        const auto fn = reinterpret_cast<Fn>(GetProcAddress(GetModuleHandleW(L"ntdll.dll"), "RtlGetVersion"));
        return fn && fn(&v) == 0 ? v.dwBuildNumber : 0;
    }();
    return build;
}

}  // namespace mc
