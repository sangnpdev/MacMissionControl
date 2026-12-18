#pragma once
// Unified, lightweight native Control Center window (Direct2D + DirectWrite + Windows 11 Mica).
// Zero idle footprint: creates HWND and D2D resources only while open, and releases everything on close.
#include <windows.h>
#include <d2d1_1.h>
#include <dwrite.h>
#include <wrl/client.h>

#include <functional>
#include <memory>
#include <string>
#include <vector>

#include "animation/animation.h"
#include "app/edge_poc.h"
#include "app/update_checker.h"
#include "config/animation_config.h"
#include "effects/effects_types.h"
#include "ui/control_center_layout.h"
#include "window/app_registry.h"

namespace mc {

struct ControlCenterHost {
    std::function<AnimationConfig()> config;
    std::function<void(const AnimationConfig&)> applyConfig;
    std::function<void()> resetConfig;
    std::function<void()> openOverview;

    std::function<bool()> trafficRunning;
    std::function<void(bool)> setTrafficRunning;
    std::function<std::vector<AppInfo>()> trafficDetected;
    std::function<RegistryData&()> trafficUser;
    std::function<void()> trafficChanged;

    // Full integrated Velora Effects host callbacks
    std::function<effects::EffectsConfig()> effectsConfig;
    std::function<void(const effects::EffectsConfig&)> applyEffectsConfig;
    std::function<void()> resetEffectsConfig;
    std::function<effects::RuntimeMetrics()> effectsMetrics;
    std::function<std::string()> effectsWeatherSummary;
    std::function<void()> clearEffectsDeposits;
    std::function<void()> triggerEffectsCelebration;
    std::function<void()> retryEffectsGpu;
    std::function<void(const std::string&)> openDecorate;  // Decorate mode for a theme's stickers

    std::function<bool()> autostartEnabled;
    std::function<void(bool)> setAutostart;
    std::function<void()> openConfigFolder;
    std::function<void()> openGitHub;
    std::function<void(const std::wstring&)> openUrl;
    std::function<UpdateResult()> updateStatus;
    std::function<void()> checkUpdates;
    std::function<void()> onClosed;
};

class ControlCenterWindow {
public:
    void show(HINSTANCE inst, ControlCenterHost host, ui::ControlCenterPage initialPage = ui::ControlCenterPage::Home);
    void close();
    void refresh();
    bool isOpen() const { return hwnd_ != nullptr; }

private:
    enum class ControlKind { Toggle, Slider, Button, Segment, EffectCard, ThemeCard };

    struct Control {
        int id = 0;
        ControlKind kind = ControlKind::Button;
        Rect rect;
        Rect hitRect;     // primary interactive region
        Rect auxHitRect;  // secondary button inside EffectCard ("Tune")
        std::wstring title;
        std::wstring subtitle;
        std::wstring valueText;
        std::wstring badgeText;
        bool checked = false;
        bool primary = false;
        double value = 0.0;  // normalized 0..1 for Slider
        bool selected = false;
        effects::EffectId effectId = effects::EffectId::E01_WinterSnow;
        int extraIndex = -1;  // e.g. rule index
        std::wstring extraKey;  // e.g. lowercase exe name for Traffic Lights rows
        std::string themeId;    // ThemeCard
    };

    struct CardBox {
        Rect rect;
        std::wstring heading;
        std::wstring badge;
        bool badgeOk = false;
    };

    struct KeycapRow {
        Rect rect;
        std::wstring keys;
        std::wstring label;
    };

    struct PreviewBanner {
        Rect artRect;
        Rect titleRect;
        Rect descRect;
        effects::EffectId effectId = effects::EffectId::E01_WinterSnow;
        effects::EffectParams params;  // what the live demo runs with: the sliders below change it as they move
        bool active = false;
        std::wstring title;
        std::wstring desc;
        // A theme demo runs these layers instead (and shows its greeting); key tells one demo from another.
        std::vector<effects::EffectLayerConfig> layers;
        std::string key;
        std::string bannerText;
    };

    // Live demo of the selected effect on the Parameters tab: the real simulation and renderer on a small mock
    // desktop with one window. Runs only while that banner is on screen.
    struct EffectPreview;
    std::shared_ptr<EffectPreview> preview_;
    bool drawEffectPreview(const PreviewBanner& b, double now);

    static LRESULT CALLBACK wndProc(HWND, UINT, WPARAM, LPARAM);
    LRESULT onMessage(UINT msg, WPARAM wp, LPARAM lp);

    double nowSec() const;
    double dpiScale() const { return double(dpi_) / 96.0; }
    bool reducedMotion() const;
    void refreshThemeAndBackdrop();
    bool ensureD2D();
    void discardD2D();
    void rebuildScene();
    void render();
    void scheduleAnim();
    void selectPage(ui::ControlCenterPage p);
    void onClickControl(const Control& c, bool auxClicked);
    void updateSliderAt(int id, double x);

    HWND hwnd_ = nullptr;
    HINSTANCE inst_ = nullptr;
    ControlCenterHost host_;
    int dpi_ = 96;
    int width_ = 0;
    int height_ = 0;
    bool dark_ = true;
    bool mica_ = false;
    LARGE_INTEGER freq_{};

    ui::ThemePalette theme_;
    ui::ControlCenterShellLayout shell_;
    ui::ControlCenterPage page_ = ui::ControlCenterPage::Home;
    double scrollY_ = 0.0;
    double contentHeight_ = 0.0;

    // Integrated Velora Effects & Traffic Lights UI state
    int fxSubTab_ = 0;   // 0=Catalog, 1=Parameters, 2=Automation, 3=Performance
    int fxCatFilter_ = 0;  // 0=All, 1..7=EffectCategory+1
    int fxThemeGroup_ = 0;  // Themes tab filter: 0=All, 1..6=ThemeGroup+1
    std::string fxThemeSel_ = "int-christmas";  // the theme shown in the demo on the Themes tab
    effects::EffectId fxSelected_ = effects::EffectId::E02_GoldenMai;
    int tlSubTab_ = 0;   // 0=Detected, 1=Custom Enabled, 2=Excluded
    int recordingHotkey_ = 0;  // 0=none, 1=overview hotkey, 2=app expose hotkey
    double hoverAnimStart_ = 0.0;
    std::wstring configToast_;
    bool configToastOk_ = true;

    int hoverNav_ = -1;
    int hoverCtrl_ = -1;
    bool hoverAux_ = false;
    int dragSliderId_ = 0;
    bool trackingMouse_ = false;
    bool animating_ = false;
    anim::AnimatedValue navIndicatorY_;

    std::vector<CardBox> cards_;
    std::vector<Control> controls_;
    std::vector<KeycapRow> keycaps_;
    std::vector<PreviewBanner> banners_;

    Microsoft::WRL::ComPtr<ID2D1Factory1> d2dFactory_;
    Microsoft::WRL::ComPtr<ID2D1HwndRenderTarget> rt_;
    Microsoft::WRL::ComPtr<IDWriteFactory> dwrite_;
    Microsoft::WRL::ComPtr<IDWriteTextFormat> fmtBrand_;
    Microsoft::WRL::ComPtr<IDWriteTextFormat> fmtTitle_;
    Microsoft::WRL::ComPtr<IDWriteTextFormat> fmtHeading_;
    Microsoft::WRL::ComPtr<IDWriteTextFormat> fmtBody_;
    Microsoft::WRL::ComPtr<IDWriteTextFormat> fmtSub_;
    Microsoft::WRL::ComPtr<IDWriteTextFormat> fmtSubWrap_;
    Microsoft::WRL::ComPtr<IDWriteTextFormat> fmtBadge_;
    Microsoft::WRL::ComPtr<ID2D1SolidColorBrush> brush_;
};

}  // namespace mc
