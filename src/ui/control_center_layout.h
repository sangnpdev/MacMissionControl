#pragma once
// Pure geometry, theme tokens, and feel presets for the native VeloraLumina Control Center.
// Stays free of <windows.h> so layout, hit-testing, and scroll math are unit-tested.
#include <array>
#include <cstddef>
#include <string_view>

#include "animation/animation.h"
#include "core/geometry.h"

namespace mc::ui {

struct ColorRGBA {
    float r = 0.f;
    float g = 0.f;
    float b = 0.f;
    float a = 1.f;
};

struct ThemePalette {
    bool dark = true;
    bool mica = false;  // when true, window background stays transparent so DWM Mica shows through
    ColorRGBA windowBg;
    ColorRGBA sidebarBg;
    ColorRGBA cardBg;
    ColorRGBA cardHover;
    ColorRGBA border;
    ColorRGBA divider;
    ColorRGBA textPrimary;
    ColorRGBA textSecondary;
    ColorRGBA textMuted;
    ColorRGBA accent;
    ColorRGBA accentHover;
    ColorRGBA accentText;
    ColorRGBA pillSelected;
    ColorRGBA switchTrackOff;
    ColorRGBA switchKnob;
    ColorRGBA sliderTrack;
    ColorRGBA keycapBg;
    ColorRGBA statusOk;
    ColorRGBA statusOff;
};

ThemePalette makeThemePalette(bool dark, bool mica);

enum class ControlCenterPage {
    Home = 0,
    MissionControl,
    TrafficLights,
    Effects,
    System,
    Count
};

constexpr int kControlCenterPageCount = int(ControlCenterPage::Count);

struct ControlCenterShellLayout {
    Rect sidebar;
    Rect brandRect;
    Rect versionRect;
    std::array<Rect, kControlCenterPageCount> navItems{};
    Rect header;
    Rect viewport;       // visible scrollable content region
    Rect contentColumn;  // centered / padded content column inside viewport
    double sidebarWidth = 0.0;
    double cardRadius = 0.0;
    double itemRadius = 0.0;
    double pad = 0.0;
    double gap = 0.0;
};

ControlCenterShellLayout layoutControlCenterShell(double width, double height, double dpiScale);

// Returns page index [0..kControlCenterPageCount-1] or -1 if outside sidebar items.
int hitSidebarItem(const ControlCenterShellLayout& shell, double x, double y);

// Clamps scroll offset into [0, max(0, contentHeight - viewportHeight)].
double clampScrollOffset(double offset, double contentHeight, double viewportHeight);

// Computes normalized slider value in [0, 1] from pointer x inside `track`.
double sliderValueFromX(const Rect& track, double x);

// Mission Control animation feel presets mapped to entrance/exit spring parameters.
enum class FeelPreset {
    Snappy = 0,
    Balanced,
    MacSmooth,
    Custom
};

struct FeelSprings {
    anim::SpringParams entrance;
    anim::SpringParams exit;
};

FeelSprings springsForFeel(FeelPreset preset);
FeelPreset detectFeelPreset(const anim::SpringParams& entrance, const anim::SpringParams& exit);

// Case-insensitive multi-token search used by Mission Control Type-to-Filter.
// Empty query always matches. Every whitespace-separated token must appear in `title`.
bool matchesWindowSearch(std::wstring_view title, std::wstring_view query);

// Compares dotted semantic versions (optional leading 'v', e.g. "0.9.6" vs "v0.9.7").
// Returns true iff `candidate` is strictly newer than `current`.
bool isNewerVersion(std::string_view current, std::string_view candidate);

// Next index in a circular window list (e.g. macOS-style Alt+` same-app cycling).
std::size_t nextCycleIndex(std::size_t count, std::size_t current, bool reverse);

}  // namespace mc::ui
