#pragma once
// Always-on-Top Window Pin with subtle click-through accent border.
// Zero idle footprint: creates overlay windows and per-process WinEvent hooks ONLY while at least
// one window is pinned; destroys everything as soon as all windows are unpinned or closed.
#include <windows.h>
#include <d2d1_1.h>
#include <wrl/client.h>

#include <unordered_map>

namespace mc {

class WindowPin {
public:
    ~WindowPin() { clearAll(); }

    // Toggles HWND_TOPMOST on `w`. Returns true if `w` is now pinned, false if unpinned or ineligible.
    bool toggle(HINSTANCE inst, HWND w);
    bool isPinned(HWND w) const;
    void setSuppressed(bool suppressed);
    void clearAll();

private:
    struct Entry {
        HWND target = nullptr;
        HWND border = nullptr;
        DWORD pid = 0;
        HWINEVENTHOOK hook = nullptr;
        int lastW = 0;
        int lastH = 0;
    };

    static void CALLBACK winEventProc(HWINEVENTHOOK, DWORD, HWND, LONG, LONG, DWORD, DWORD);
    static LRESULT CALLBACK wndProc(HWND, UINT, WPARAM, LPARAM);
    static bool canPin(HWND w);

    void updateBorder(Entry& e);
    void paintBorder(Entry& e, int w, int h, double dpiScale);
    void removeEntry(HWND target);

    HINSTANCE inst_ = nullptr;
    bool suppressed_ = false;
    Microsoft::WRL::ComPtr<ID2D1Factory1> d2d_;
    std::unordered_map<HWND, Entry> pinned_;
};

}  // namespace mc
