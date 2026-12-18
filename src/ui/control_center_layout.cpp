#include "ui/control_center_layout.h"

#include <algorithm>
#include <cmath>
#include <string>

namespace mc::ui {

namespace {

constexpr ColorRGBA rgba(int r, int g, int b, float a = 1.f) {
    return {r / 255.f, g / 255.f, b / 255.f, a};
}

}  // namespace

ThemePalette makeThemePalette(bool dark, bool mica) {
    ThemePalette p;
    p.dark = dark;
    p.mica = mica;
    if (dark) {
        p.windowBg = mica ? rgba(0, 0, 0, 0.0f) : rgba(28, 28, 30, 1.0f);
        p.sidebarBg = mica ? rgba(255, 255, 255, 0.035f) : rgba(36, 36, 39, 1.0f);
        p.cardBg = mica ? rgba(255, 255, 255, 0.055f) : rgba(44, 44, 48, 1.0f);
        p.cardHover = mica ? rgba(255, 255, 255, 0.09f) : rgba(54, 54, 58, 1.0f);
        p.border = rgba(255, 255, 255, 0.09f);
        p.divider = rgba(255, 255, 255, 0.07f);
        p.textPrimary = rgba(246, 246, 248, 0.96f);
        p.textSecondary = rgba(206, 208, 214, 0.78f);
        p.textMuted = rgba(164, 168, 176, 0.62f);
        p.accent = rgba(96, 165, 250, 1.0f);
        p.accentHover = rgba(120, 182, 255, 1.0f);
        p.accentText = rgba(14, 18, 26, 1.0f);
        p.pillSelected = rgba(255, 255, 255, 0.11f);
        p.switchTrackOff = rgba(255, 255, 255, 0.16f);
        p.switchKnob = rgba(255, 255, 255, 0.98f);
        p.sliderTrack = rgba(255, 255, 255, 0.18f);
        p.keycapBg = rgba(255, 255, 255, 0.09f);
        p.statusOk = rgba(52, 211, 153, 1.0f);
        p.statusOff = rgba(156, 163, 175, 0.65f);
    } else {
        p.windowBg = mica ? rgba(0, 0, 0, 0.0f) : rgba(245, 246, 248, 1.0f);
        p.sidebarBg = mica ? rgba(255, 255, 255, 0.35f) : rgba(238, 240, 244, 1.0f);
        p.cardBg = mica ? rgba(255, 255, 255, 0.72f) : rgba(255, 255, 255, 1.0f);
        p.cardHover = mica ? rgba(255, 255, 255, 0.92f) : rgba(248, 250, 252, 1.0f);
        p.border = rgba(15, 23, 42, 0.09f);
        p.divider = rgba(15, 23, 42, 0.07f);
        p.textPrimary = rgba(17, 24, 39, 0.96f);
        p.textSecondary = rgba(55, 65, 81, 0.84f);
        p.textMuted = rgba(107, 114, 128, 0.78f);
        p.accent = rgba(0, 103, 192, 1.0f);
        p.accentHover = rgba(0, 120, 212, 1.0f);
        p.accentText = rgba(255, 255, 255, 1.0f);
        p.pillSelected = rgba(15, 23, 42, 0.075f);
        p.switchTrackOff = rgba(15, 23, 42, 0.18f);
        p.switchKnob = rgba(255, 255, 255, 1.0f);
        p.sliderTrack = rgba(15, 23, 42, 0.15f);
        p.keycapBg = rgba(15, 23, 42, 0.06f);
        p.statusOk = rgba(16, 150, 96, 1.0f);
        p.statusOff = rgba(107, 114, 128, 0.6f);
    }
    return p;
}

ControlCenterShellLayout layoutControlCenterShell(double width, double height, double dpiScale) {
    const double s = std::max(0.5, dpiScale);
    const double w = std::max(0.0, width);
    const double h = std::max(0.0, height);
    auto px = [&](double dip) { return std::round(dip * s); };

    ControlCenterShellLayout out;
    out.sidebarWidth = std::min(px(220.0), std::round(w * 0.34));
    out.cardRadius = px(10.0);
    out.itemRadius = px(7.0);
    out.pad = px(20.0);
    out.gap = px(12.0);

    out.sidebar = {0.0, 0.0, out.sidebarWidth, h};
    const double sidePad = px(12.0);
    out.brandRect = {sidePad + px(6.0), px(18.0), std::max(0.0, out.sidebarWidth - sidePad * 2 - px(6.0)), px(26.0)};
    out.versionRect = {sidePad + px(6.0), out.brandRect.bottom() + px(2.0), out.brandRect.w, px(18.0)};

    const double navTop = out.versionRect.bottom() + px(18.0);
    const double navH = px(36.0);
    const double navGap = px(4.0);
    for (int i = 0; i < kControlCenterPageCount; ++i) {
        out.navItems[std::size_t(i)] = {
            sidePad,
            navTop + i * (navH + navGap),
            std::max(0.0, out.sidebarWidth - sidePad * 2),
            navH
        };
    }

    const double mainX = out.sidebarWidth;
    const double mainW = std::max(0.0, w - mainX);
    const double headerH = px(64.0);
    out.header = {mainX, 0.0, mainW, headerH};
    out.viewport = {mainX, headerH, mainW, std::max(0.0, h - headerH)};

    const double colPad = px(24.0);
    const double maxColW = px(760.0);
    const double availW = std::max(0.0, mainW - colPad * 2);
    const double colW = std::min(availW, maxColW);
    const double colX = mainX + colPad + std::round((availW - colW) * 0.5);
    out.contentColumn = {colX, headerH, colW, out.viewport.h};
    return out;
}

int hitSidebarItem(const ControlCenterShellLayout& shell, double x, double y) {
    for (int i = 0; i < kControlCenterPageCount; ++i) {
        if (shell.navItems[std::size_t(i)].contains(x, y)) return i;
    }
    return -1;
}

double clampScrollOffset(double offset, double contentHeight, double viewportHeight) {
    const double maxScroll = std::max(0.0, contentHeight - viewportHeight);
    return std::clamp(offset, 0.0, maxScroll);
}

double sliderValueFromX(const Rect& track, double x) {
    if (track.w <= 0.0) return 0.0;
    return std::clamp((x - track.x) / track.w, 0.0, 1.0);
}

FeelSprings springsForFeel(FeelPreset preset) {
    switch (preset) {
    case FeelPreset::Snappy:
        return {{620.0, 0.96, 1.0, 0.0}, {900.0, 0.96, 1.0, 0.0}};
    case FeelPreset::MacSmooth:
        return {{310.0, 0.90, 1.0, 0.0}, {520.0, 0.92, 1.0, 0.0}};
    case FeelPreset::Balanced:
    default:
        return {{420.0, 0.94, 1.0, 0.0}, {700.0, 0.94, 1.0, 0.0}};
    }
}

FeelPreset detectFeelPreset(const anim::SpringParams& entrance, const anim::SpringParams& exit) {
    auto near = [](const anim::SpringParams& a, const anim::SpringParams& b) {
        return std::abs(a.stiffness - b.stiffness) <= 12.0 && std::abs(a.dampingRatio - b.dampingRatio) <= 0.03;
    };
    for (FeelPreset p : {FeelPreset::Snappy, FeelPreset::Balanced, FeelPreset::MacSmooth}) {
        const auto s = springsForFeel(p);
        if (near(entrance, s.entrance) && near(exit, s.exit)) return p;
    }
    return FeelPreset::Custom;
}

bool matchesWindowSearch(std::wstring_view title, std::wstring_view query) {
    auto lower = [](wchar_t c) -> wchar_t {
        return (c >= L'A' && c <= L'Z') ? wchar_t(c - L'A' + L'a') : c;
    };
    std::wstring hay;
    hay.reserve(title.size());
    for (wchar_t c : title) hay.push_back(lower(c));

    std::size_t i = 0;
    while (i < query.size()) {
        while (i < query.size() && (query[i] == L' ' || query[i] == L'\t')) ++i;
        if (i >= query.size()) break;
        std::size_t j = i;
        while (j < query.size() && query[j] != L' ' && query[j] != L'\t') ++j;
        std::wstring tok;
        tok.reserve(j - i);
        for (std::size_t k = i; k < j; ++k) tok.push_back(lower(query[k]));
        if (hay.find(tok) == std::wstring::npos) return false;
        i = j;
    }
    return true;
}

bool isNewerVersion(std::string_view current, std::string_view candidate) {
    auto parse = [](std::string_view s) {
        std::array<int, 3> v{0, 0, 0};
        if (!s.empty() && (s[0] == 'v' || s[0] == 'V')) s.remove_prefix(1);
        int part = 0;
        for (char c : s) {
            if (c >= '0' && c <= '9') {
                v[std::size_t(part)] = v[std::size_t(part)] * 10 + (c - '0');
            } else if (c == '.' && part < 2) {
                ++part;
            } else {
                break;  // stop at pre-release suffix like -beta
            }
        }
        return v;
    };
    const auto a = parse(current);
    const auto b = parse(candidate);
    for (int i = 0; i < 3; ++i) {
        if (b[std::size_t(i)] != a[std::size_t(i)]) return b[std::size_t(i)] > a[std::size_t(i)];
    }
    return false;
}

std::size_t nextCycleIndex(std::size_t count, std::size_t current, bool reverse) {
    if (count == 0) return 0;
    const std::size_t idx = current % count;
    return reverse ? (idx + count - 1) % count : (idx + 1) % count;
}

}  // namespace mc::ui
