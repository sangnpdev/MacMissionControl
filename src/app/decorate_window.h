#pragma once
// Decorate mode (ADR-017): a full-screen editor over one monitor where the user places a theme's stickers (or their
// own PNG), drags them anywhere, turns them through 360 degrees and sizes them. Nothing exists while it is closed:
// the window, its D3D11/D2D/DirectComposition devices and the sprite atlas are made on open and released on close.
// It runs on the UI thread and draws only when something changes or moves (frame_pacer while springs run).
#include <windows.h>
#include <d2d1_3.h>
#include <d3d11.h>
#include <dcomp.h>
#include <dwrite.h>
#include <dxgi1_3.h>
#include <wrl/client.h>

#include <functional>
#include <map>
#include <memory>
#include <string>
#include <vector>

#include "animation/animation.h"
#include "effects/decor_model.h"
#include "effects/effects_assets.h"

namespace mc {

struct DecorateHost {
    std::function<effects::DecorDocument()> load;
    std::function<bool(const effects::DecorDocument&)> save;
    std::function<void(bool)> setEditing;           // the overlay leaves the stickers to the editor meanwhile
    std::function<void(const std::string&)> useTheme;  // show the theme being decorated once the editor closes
    std::function<void()> onClosed;
    bool vietnamese = true;
};

class DecorateWindow {
public:
    ~DecorateWindow() { close(); }
    void show(HINSTANCE inst, DecorateHost host, const std::string& themeId);
    void close();
    bool isOpen() const { return hwnd_ != nullptr; }

private:
    struct Live {  // eased look of one sticker; the model holds where it really is
        anim::AnimatedValue appear{0.0}, angle{0.0}, size{0.0}, lift{1.0};
        bool dying = false;
    };
    struct DockSlot {
        effects::SpriteKind sprite = effects::SpriteKind::GiftBox;
        std::uint8_t variant = 0;
        int action = 0;  // 0 add sprite, 1 import picture, 2 next monitor, 3 done
        double cx = 0.0;
        anim::AnimatedValue scale{1.0};
    };
    enum class Drag { None, Move, Rotate, Resize };

    static LRESULT CALLBACK wndProc(HWND, UINT, WPARAM, LPARAM);
    LRESULT onMessage(UINT msg, WPARAM wp, LPARAM lp);
    bool openOnMonitor(HMONITOR mon);
    void releaseTarget();
    bool createDevices();
    void render();
    void requestFrame();
    void layoutDock();
    double now() const;
    double px(double dip) const { return dip * dpi_; }
    bool reducedMotion() const;
    std::vector<effects::DecorItem*> itemsHere();
    effects::DecorItem* itemById(std::uint32_t id);
    Live& live(const effects::DecorItem& it);
    void addSticker(effects::SpriteKind sprite, std::uint8_t variant, const std::string& texture);
    void removeSelected();
    void turnSelected(double deg);
    void scaleSelected(double k);
    void commit();
    void finish();
    int dockHit(double x, double y) const;
    bool handleHit(const effects::DecorItem& it, double x, double y, Drag& which) const;

    HWND hwnd_ = nullptr;
    HINSTANCE inst_ = nullptr;
    DecorateHost host_;
    std::string themeId_;
    effects::DecorDocument doc_;
    std::string monitorName_;
    bool monitorPrimary_ = false;
    Rect bounds_;  // the monitor, physical px
    double dpi_ = 1.0;
    LARGE_INTEGER freq_{};

    std::uint32_t selected_ = 0;
    Drag drag_ = Drag::None;
    double grabDx_ = 0.0, grabDy_ = 0.0, grabAngle_ = 0.0;
    double mouseX_ = -1e9, mouseY_ = -1e9;
    std::map<std::uint32_t, Live> live_;
    std::vector<std::pair<effects::DecorItem, Live>> ghosts_;  // removed stickers shrinking away
    int pressedDock_ = -1;
    bool modal_ = false;  // a file dialog is up: losing focus to it does not end the editor
    std::vector<DockSlot> dock_;
    Rect dockRect_;
    int hoverDock_ = -1;
    anim::AnimatedValue shown_{0.0};  // the dim and the dock fade in on open and out on close
    bool closing_ = false;
    bool framePending_ = false;
    std::string toast_;
    double toastUntil_ = 0.0;

    Microsoft::WRL::ComPtr<ID3D11Device> d3d_;
    Microsoft::WRL::ComPtr<IDXGIFactory2> dxgiFactory_;
    Microsoft::WRL::ComPtr<ID2D1Factory1> d2dFactory_;
    Microsoft::WRL::ComPtr<ID2D1Device> d2d_;
    Microsoft::WRL::ComPtr<ID2D1DeviceContext> dc_;
    Microsoft::WRL::ComPtr<IDWriteFactory> dwrite_;
    Microsoft::WRL::ComPtr<IDCompositionDevice> comp_;
    Microsoft::WRL::ComPtr<IDCompositionTarget> compTarget_;
    Microsoft::WRL::ComPtr<IDCompositionVisual> visual_;
    Microsoft::WRL::ComPtr<IDXGISwapChain1> swap_;
    Microsoft::WRL::ComPtr<ID2D1Bitmap1> target_;
    Microsoft::WRL::ComPtr<IDWriteTextFormat> fmtHint_, fmtLabel_;
    effects::EffectAssets assets_;
};

}  // namespace mc
