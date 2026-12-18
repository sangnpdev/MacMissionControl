#pragma once
// Decorate mode (ADR-017): stickers the user places on the screen for a theme (a snowman, a gift box, Santa...),
// each moved anywhere, turned through 360 degrees and sized. Saved as %LOCALAPPDATA%\MissionControl\decor.json.
// Pure: no <windows.h>; tested in tests/unit_tests.cpp.
#include <cstdint>
#include <string>
#include <string_view>
#include <vector>

#include "core/geometry.h"
#include "effects/effects_simulation.h"

namespace mc::effects {

inline constexpr std::size_t kMaxDecorItemsPerTheme = 64;
inline constexpr std::size_t kMaxDecorScenes = 128;
inline constexpr std::size_t kMaxDecorFileBytes = 1024 * 1024;
inline constexpr double kDecorMinSizeDip = 16.0;
inline constexpr double kDecorMaxSizeDip = 480.0;

struct DecorItem {
    std::uint32_t id = 0;
    SpriteKind sprite = SpriteKind::GiftBox;
    std::uint8_t variant = 0;
    std::string customAsset;  // a managed texture id ("tex_...") drawn instead of the sprite
    std::string monitor;      // device name of the monitor it sits on ("" = primary)
    double fx = 0.5, fy = 0.5;  // centre, as a fraction of that monitor's bounds
    double sizeDip = 96.0;
    double angleDeg = 0.0;      // [-180, 180)
    bool flipX = false;
    bool operator==(const DecorItem&) const = default;
};

struct DecorScene {
    std::string themeId;
    std::vector<DecorItem> items;  // drawn in order: the last is on top
    bool operator==(const DecorScene&) const = default;
};

struct DecorDocument {
    std::vector<DecorScene> scenes;
    bool operator==(const DecorDocument&) const = default;
};

double normalizeAngleDeg(double a);
// Brings every field into range (position on screen, size, angle, variant, id strings).
void clampDecorItem(DecorItem& it);
const DecorScene* findDecorScene(const DecorDocument& doc, std::string_view themeId);
// The scene for a theme, made if needed; nullptr when kMaxDecorScenes are already there.
DecorScene* decorSceneFor(DecorDocument& doc, std::string_view themeId);
std::uint32_t nextDecorItemId(const DecorScene& scene);

std::string serializeDecor(const DecorDocument& doc);
// Strict on structure, lenient on items: a bad item is dropped, a bad file is rejected whole (error says why).
bool parseDecor(std::string_view text, DecorDocument& out, std::string& error);

// Where an item is on its monitor, in physical pixels.
struct PlacedDecor {
    double cx = 0.0, cy = 0.0, size = 0.0;
};
PlacedDecor placeDecorItem(const DecorItem& it, const Rect& monitorBounds, double dpiScale);
// The point (physical px) is on the item: inside its turned square, with `slackPx` around it.
bool decorItemHit(const DecorItem& it, const Rect& monitorBounds, double dpiScale, double x, double y, double slackPx = 0.0);
// The fractional position for a centre at (x, y) on a monitor, kept on the screen.
void moveDecorItemTo(DecorItem& it, const Rect& monitorBounds, double x, double y);

}  // namespace mc::effects
