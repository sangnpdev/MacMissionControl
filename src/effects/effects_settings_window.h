#pragma once
// Native Win32 Common-Controls v6 DPI-aware Velora Effects Settings & Effect Studio window.
// Matches the visual design language of SettingsWindow (src/app/settings_window.cpp).
// Includes a live interactive GPU/D2D Effect Studio preview with draggable synthetic windows & taskbar.
#include <windows.h>
#include <commctrl.h>
#include <d2d1_1.h>
#include <d3d11.h>
#include <dwrite.h>
#include <wrl/client.h>

#include <string>
#include <vector>

#include "effects/effects_assets.h"
#include "effects/effects_manager.h"
#include "effects/effects_simulation.h"

namespace mc::effects {

class EffectsSettingsWindow {
public:
    ~EffectsSettingsWindow() { close(); }

    void show(HINSTANCE inst, EffectsManager* mgr);
    void close();
    bool isOpen() const { return hwnd_ != nullptr; }
    bool preTranslate(MSG* msg);

private:
    static LRESULT CALLBACK wndProc(HWND h, UINT msg, WPARAM wp, LPARAM lp);
    static LRESULT CALLBACK previewWndProc(HWND h, UINT msg, WPARAM wp, LPARAM lp);
    LRESULT onMessage(UINT msg, WPARAM wp, LPARAM lp);
    LRESULT onPreviewMessage(HWND h, UINT msg, WPARAM wp, LPARAM lp);

    void createControls();
    void layoutControls();
    void showTab(int tab);
    void syncFromManager();
    void pushDraftLive();
    void commitDraft();
    void cancelDraft();

    void populateEffectsList();
    void populateParamsForSelected();
    void readParamsFromControls();
    void populateAutomation();
    void populateStudioPresets();
    void populatePerformance();
    void updateStatusBar();

    void onCommand(int id, int code);
    void onHScroll(HWND slider);
    void onImportPreset();
    void onExportPreset();
    void onImportTexture();
    void onDuplicatePreset();
    void onAddExcludedApp();

    // Live interactive Effect Studio preview (shared EffectsSimulation + EffectAssets + drawPacketToContext)
    void initPreviewGraphics();
    void destroyPreviewGraphics();
    void tickAndRenderPreview();
    SceneSnapshot buildStudioSnapshot(double nowSec) const;

    int S(int px) const;
    EffectLayerConfig* findOrAddLayer(EffectId id, bool createIfMissing);
    const EffectLayerConfig* findLayer(EffectId id) const;

    HINSTANCE inst_ = nullptr;
    EffectsManager* mgr_ = nullptr;
    HWND hwnd_ = nullptr;
    HFONT font_ = nullptr, boldFont_ = nullptr;
    int dpi_ = 96;
    int tabIndex_ = 0;
    bool updatingUi_ = false;

    // Draft config edited in Settings/Studio; Apply commits & persists, Cancel reverts to committed_.
    EffectsConfig committed_;
    EffectsConfig draft_;
    EffectId selectedEffect_ = EffectId::E01_WinterSnow;
    int categoryFilter_ = 0;  // 0=All, 1..7=EffectCategory

    // Header & global controls
    HWND chkMaster_ = nullptr, lblStatus_ = nullptr, btnApply_ = nullptr, btnCancel_ = nullptr;
    HWND btnReset_ = nullptr, btnClearDep_ = nullptr, btnRetryGpu_ = nullptr, tab_ = nullptr;

    // Tab 0: Atmosphere & Effects Catalog
    HWND cmbCategory_ = nullptr, lstEffects_ = nullptr, txtDesc_ = nullptr;
    HWND cmbPreset_ = nullptr, btnApplyPreset_ = nullptr, btnCelebrate_ = nullptr;
    std::vector<EffectId> visibleEffects_;

    // Tab 1: Parameters (12 live sliders + 5 checkboxes)
    struct SliderRow {
        HWND label = nullptr, slider = nullptr, value = nullptr;
    };
    SliderRow sldDensity_, sldSize_, sldSpeed_, sldWind_, sldWindDir_, sldGravity_;
    SliderRow sldOpacity_, sldGlow_, sldDepth_, sldMelt_, sldRatio_, sldCursorStr_;
    HWND chkCollision_ = nullptr, chkAccum_ = nullptr, chkTaskbar_ = nullptr, chkCursor_ = nullptr, chkFlashOptIn_ = nullptr;
    HWND lblParamTitle_ = nullptr;

    // Tab 2: Effect Studio (Live Interactive Preview + Preset Import/Export + Custom Texture)
    HWND previewHwnd_ = nullptr, lstStudioPresets_ = nullptr, lblStudioHint_ = nullptr;
    HWND btnStudioDup_ = nullptr, btnStudioImport_ = nullptr, btnStudioExport_ = nullptr;
    HWND btnStudioTex_ = nullptr, btnStudioDel_ = nullptr, btnStudioClear_ = nullptr;
    std::vector<EffectsPreset> allPresets_;

    // Tab 3: Automation (Dynamic Effects & Optional Weather)
    HWND chkAuto_ = nullptr, chkManualOverride_ = nullptr, lstRules_ = nullptr;
    HWND lblBday_ = nullptr, edtBdayMonth_ = nullptr, edtBdayDay_ = nullptr, btnTaskCelebrate_ = nullptr;
    HWND chkWeather_ = nullptr, lblCity_ = nullptr, edtCity_ = nullptr, lblWeatherStatus_ = nullptr;

    // Tab 4: Performance & Scope
    HWND lblFps_ = nullptr, cmbFps_ = nullptr, lblQuality_ = nullptr, cmbQuality_ = nullptr;
    HWND lblMonScope_ = nullptr, cmbMonScope_ = nullptr, lstMonitors_ = nullptr;
    HWND lblExcl_ = nullptr, lstExcl_ = nullptr, btnExclAdd_ = nullptr, btnExclRem_ = nullptr;
    HWND chkPauseFs_ = nullptr, chkPauseBatt_ = nullptr, chkReduceMot_ = nullptr, chkQuiet_ = nullptr, chkAllowPoc_ = nullptr;
    std::vector<MonitorGeom> liveMonitors_;

    // Studio Preview D2D/Simulation state (isolated from desktop EffectsManager)
    Microsoft::WRL::ComPtr<ID3D11Device> pvD3d_;
    Microsoft::WRL::ComPtr<ID2D1Factory1> pvD2dFactory_;
    Microsoft::WRL::ComPtr<ID2D1Device> pvD2d_;
    Microsoft::WRL::ComPtr<ID2D1HwndRenderTarget> pvRt_;
    Microsoft::WRL::ComPtr<ID2D1DeviceContext> pvDc_;
    Microsoft::WRL::ComPtr<IDWriteFactory> pvDwrite_;
    EffectAssets pvAssets_;
    EffectsSimulation pvSim_{0x57AD10u};
    PerformancePolicy pvPerf_;
    Rect mockWinBack_{60, 120, 260, 170};
    Rect mockWinFront_{230, 85, 220, 155};
    double mockVx_[2] = {0, 0}, mockVy_[2] = {0, 0};
    int draggingMock_ = -1;
    POINT dragOffset_{0, 0};
    EphemeralCursorInput pvCursor_;
    std::uint64_t pvRev_ = 0;
    double pvLastTime_ = 0.0;
};

}  // namespace mc::effects
