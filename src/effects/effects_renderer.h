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

// Draws sprites from EffectAssets' atlas in batches (see effects_renderer.cpp); falls back to one DrawBitmap each.
class SpriteRun {
public:
    SpriteRun(ID2D1DeviceContext* dc, EffectAssets& assets);
    ~SpriteRun() { flush(); }
    // flipX scales the sprite's own x axis (negative mirrors it: the back of a tumbling petal); flatY squashes it
    // vertically after the rotation (a petal lying on a ledge); shade darkens it (a face turned from the light).
    // tintRgb multiplies the sprite's colour (white keeps it): one white glow orb serves every coloured spark.
    void draw(ID2D1Bitmap1* sprite, float x, float y, float size, float angleRad, float opacity, float flipX = 1.f,
              float flatY = 1.f, float shade = 1.f, std::uint32_t tintRgb = 0xFFFFFF);
    void flush();  // before drawing anything else

private:
    ID2D1DeviceContext* dc_;
    EffectAssets& assets_;
    Microsoft::WRL::ComPtr<ID2D1DeviceContext3> dc3_;
    ID2D1SpriteBatch* batch_ = nullptr;
    std::vector<D2D1_RECT_F> dst_;
    std::vector<D2D1_RECT_U> src_;
    std::vector<D2D1_COLOR_F> color_;
    std::vector<D2D1_MATRIX_3X2_F> xf_;
};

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

    // Shows each frame for a whole number of refreshes of its own monitor where one fits `fps` (pacedSyncInterval).
    // pacesItself(): the fastest such monitors then block renderFrame until they take the next frame.
    void setFrameRateCap(int fps);
    bool pacesItself() const { return pacesItself_; }
    // Time the last renderFrame spent waiting for the displays.
    double lastWaitMs() const { return lastWaitMs_; }

    // Returns currently owned overlay HWNDs so EffectsWindowTracker self-excludes them.
    std::vector<HWND> overlayHandles() const;

    // Waitable swapchain handle of the primary active target (if any) for non-busy frame pacing.
    HANDLE primaryFrameLatencyHandle() const;

    // Releases temporary GPU driver scratch memory on suspend/idle.
    void trim();

    // --bench-chrome: per monitor, how many refreshes passed between two of our frames on screen, from each swap
    // chain's own statistics (other windows do not count). "m0@240.0Hz/4L 1:a 2:b ... 6+:f" per monitor (measured rate,
    // sync interval, L = leads the loop); clears the counts.
    std::string takePacing();
    // Tests only: simulates DXGI device loss to verify G13 / T15 recovery.
    void simulateDeviceLoss() { simulatedLoss_ = true; }

private:
    struct MonitorTarget {
        std::string deviceName;
        Rect bounds;
        float dpiScale = 1.0f;
        int monitorIndex = 0;
        double measuredHz = 0;  // from the swap chain's statistics; 0 until measured
        LONGLONG rateQpc = 0;
        UINT rateRefresh = 0;
        UINT syncInterval = 0;
        bool leads = false;  // its display paces the loop
        HWND hwnd = nullptr;
        Microsoft::WRL::ComPtr<IDXGISwapChain1> swapChain;
        HANDLE waitable = nullptr;
        Microsoft::WRL::ComPtr<ID2D1Bitmap1> targetBitmap;
        Microsoft::WRL::ComPtr<IDCompositionTarget> compTarget;
        Microsoft::WRL::ComPtr<IDCompositionVisual2> visual;
        UINT statPresent = 0, statRefresh = 0;  // last frame seen on screen (--bench-chrome)
        unsigned perFrame[7] = {};
    };

    static LRESULT CALLBACK overlayWndProc(HWND h, UINT msg, WPARAM wp, LPARAM lp);
    bool createMonitorTarget(const MonitorGeom& mon, int monIdx, MonitorTarget& out);
    void destroyTargets();
    void samplePacing(MonitorTarget& t);

    HINSTANCE inst_ = nullptr;
    bool ready_ = false;
    bool visible_ = false;
    bool simulatedLoss_ = false;
    int fpsCap_ = 60;
    bool pacesItself_ = false;
    double lastWaitMs_ = 0;
    double maxWaitMs_ = 0, maxDrawMs_ = 0, maxPresentMs_ = 0, maxCommitMs_ = 0;  // --bench-chrome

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
