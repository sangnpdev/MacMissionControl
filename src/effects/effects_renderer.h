#pragma once
// Isolated GPU rendering backend & per-monitor native click-through DirectComposition overlays.
// Runs exclusively on the Effects thread; never shares D3D11/DComp devices with Mission Control's CompositorThread.
#include <windows.h>
#include <d2d1_1.h>
#include <d3d11.h>
#include <dcomp.h>
#include <dwrite.h>
#include <dxgi1_3.h>
#include <wrl/client.h>

#include <string>
#include <vector>

#include "effects/effects_assets.h"
#include "effects/effects_collision.h"
#include "effects/effects_simulation.h"

namespace mc::effects {

inline constexpr wchar_t kEffectsOverlayClass[] = L"VeloraEffectsOverlay";

// Shared GPU/D2D drawing routine used by both live desktop overlays and Effect Studio preview.
void drawPacketToContext(ID2D1DeviceContext* dc, ID2D1Factory1* factory, IDWriteFactory* dwrite, EffectAssets& assets,
                         const RenderPacket& pkt, const CollisionScene& collision, const Rect& viewportRect,
                         int monitorIndex, float dpiScale, float previewScale = 1.0f);

class EffectsRenderer {
public:
    ~EffectsRenderer() { shutdown(); }

    bool init(HINSTANCE inst);
    void shutdown();
    bool ready() const { return ready_; }

    // Synchronizes per-monitor overlay HWNDs and swapchains with current MonitorGeom topology.
    bool syncMonitors(const std::vector<MonitorGeom>& monitors);

    // Immediately hides or shows all monitor overlay HWNDs (called on overview open/close, lock, disable).
    void setVisible(bool visible);
    void clearAndPresentBlank();

    // Renders `pkt` onto every enabled monitor swapchain and commits DirectComposition.
    // Returns false if GPU device loss was detected (caller runs bounded recovery).
    bool renderFrame(const RenderPacket& pkt, const CollisionScene& collision);

    // Returns currently owned overlay HWNDs so EffectsWindowTracker self-excludes them.
    std::vector<HWND> overlayHandles() const;

    // Waitable swapchain handle of the primary active target (if any) for non-busy frame pacing.
    HANDLE primaryFrameLatencyHandle() const;

    // Releases temporary GPU driver scratch memory on suspend/idle.
    void trim();

    // Tests only: simulates DXGI device loss to verify G13 / T15 recovery.
    void simulateDeviceLoss() { simulatedLoss_ = true; }

private:
    struct MonitorTarget {
        std::string deviceName;
        Rect bounds;
        float dpiScale = 1.0f;
        int monitorIndex = 0;
        HWND hwnd = nullptr;
        Microsoft::WRL::ComPtr<IDXGISwapChain1> swapChain;
        HANDLE waitable = nullptr;
        Microsoft::WRL::ComPtr<ID2D1Bitmap1> targetBitmap;
        Microsoft::WRL::ComPtr<IDCompositionTarget> compTarget;
        Microsoft::WRL::ComPtr<IDCompositionVisual2> visual;
    };

    static LRESULT CALLBACK overlayWndProc(HWND h, UINT msg, WPARAM wp, LPARAM lp);
    bool createMonitorTarget(const MonitorGeom& mon, int monIdx, MonitorTarget& out);
    void destroyTargets();

    HINSTANCE inst_ = nullptr;
    bool ready_ = false;
    bool visible_ = false;
    bool simulatedLoss_ = false;

    Microsoft::WRL::ComPtr<ID3D11Device> d3d_;
    Microsoft::WRL::ComPtr<IDXGIFactory2> dxgiFactory_;
    Microsoft::WRL::ComPtr<ID2D1Factory1> d2dFactory_;
    Microsoft::WRL::ComPtr<ID2D1Device> d2d_;
    Microsoft::WRL::ComPtr<ID2D1DeviceContext> dc_;
    Microsoft::WRL::ComPtr<IDWriteFactory> dwrite_;
    Microsoft::WRL::ComPtr<IDCompositionDesktopDevice> compDevice_;
    EffectAssets assets_;
    std::vector<MonitorTarget> targets_;
};

}  // namespace mc::effects
