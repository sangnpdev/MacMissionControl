#pragma once
// Lightweight native Direct2D + Mica Quick Tray Flyout.
// Creates HWND and D2D resources only while shown, destroys and frees everything immediately on dismiss.
#include <windows.h>
#include <d2d1_1.h>
#include <dwrite.h>
#include <wrl/client.h>

#include <functional>
#include <string>
#include <vector>

#include "ui/control_center_layout.h"

namespace mc {

struct TrayFlyoutHost {
    bool vietnamese = false;
    std::function<bool()> trafficOn;
    std::function<void(bool)> setTraffic;
    std::function<bool()> effectsOn;
    std::function<void(bool)> setEffects;
    std::function<bool()> dimmerOn;
    std::function<void(bool)> setDimmer;
    std::function<void()> openOverview;
    std::function<void()> openControlCenter;
    std::function<void()> celebrate;  // a burst of confetti now (turns effects on if they are off)
    std::function<void()> quitApp;
    std::function<void()> onClosed;
};

class TrayFlyout {
public:
    ~TrayFlyout() { close(); }
    void showAt(HINSTANCE inst, int anchorX, int anchorY, TrayFlyoutHost host);
    void close();
    bool isOpen() const { return hwnd_ != nullptr; }

private:
    struct Item {
        int id = 0;
        Rect rect;
        std::wstring label;
        bool isToggle = false;
        bool checked = false;
        bool primary = false;
        bool danger = false;
    };

    static LRESULT CALLBACK wndProc(HWND, UINT, WPARAM, LPARAM);
    LRESULT onMessage(UINT msg, WPARAM wp, LPARAM lp);

    void initTheme();
    bool ensureD2D();
    void discardD2D();
    void rebuildItems();
    void render();

    HWND hwnd_ = nullptr;
    HINSTANCE inst_ = nullptr;
    TrayFlyoutHost host_;
    int dpi_ = 96;
    int width_ = 0;
    int height_ = 0;
    int hover_ = -1;
    bool tracking_ = false;
    ui::ThemePalette theme_;
    std::vector<Item> items_;

    Microsoft::WRL::ComPtr<ID2D1Factory1> d2dFactory_;
    Microsoft::WRL::ComPtr<ID2D1HwndRenderTarget> rt_;
    Microsoft::WRL::ComPtr<IDWriteFactory> dwrite_;
    Microsoft::WRL::ComPtr<IDWriteTextFormat> fmtHead_;
    Microsoft::WRL::ComPtr<IDWriteTextFormat> fmtBody_;
    Microsoft::WRL::ComPtr<IDWriteTextFormat> fmtBtn_;
    Microsoft::WRL::ComPtr<ID2D1SolidColorBrush> brush_;
};

}  // namespace mc
