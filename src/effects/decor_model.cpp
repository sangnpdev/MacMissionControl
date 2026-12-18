#include "effects/decor_model.h"

#include <algorithm>
#include <cmath>

#include "config/json.h"
#include "effects/effects_types.h"

namespace mc::effects {

namespace {

constexpr double kPi = 3.14159265358979323846;

json::Value num(double v) {
    json::Value j;
    j.type = json::Value::Type::Number;
    j.number = v;
    return j;
}
json::Value str(std::string s) {
    json::Value j;
    j.type = json::Value::Type::String;
    j.string = std::move(s);
    return j;
}
json::Value boolean(bool b) {
    json::Value j;
    j.type = json::Value::Type::Bool;
    j.boolean = b;
    return j;
}

double round4(double v) { return std::round(v * 10000.0) / 10000.0; }

bool readItem(const json::Value& v, DecorItem& it) {
    if (v.type != json::Value::Type::Object) return false;
    auto number = [&](const char* k, double& out) {
        const auto* f = v.find(k);
        if (!f || f->type != json::Value::Type::Number || !std::isfinite(f->number)) return false;
        out = f->number;
        return true;
    };
    double id = 0, sprite = 0, variant = 0;
    if (!number("id", id) || !number("sprite", sprite) || !number("x", it.fx) || !number("y", it.fy)) return false;
    if (id < 1 || id > 4294967295.0 || sprite < 0 || sprite >= double(kSpriteKindCount)) return false;
    it.id = std::uint32_t(id);
    it.sprite = SpriteKind(int(sprite));
    if (number("variant", variant)) it.variant = std::uint8_t(std::clamp(variant, 0.0, 255.0));
    number("size", it.sizeDip);
    number("angle", it.angleDeg);
    if (const auto* f = v.find("flip"); f && f->type == json::Value::Type::Bool) it.flipX = f->boolean;
    if (const auto* f = v.find("monitor"); f && f->type == json::Value::Type::String) it.monitor = f->string;
    if (const auto* f = v.find("texture"); f && f->type == json::Value::Type::String) {
        if (!isSafeManagedAssetId(f->string) || f->string.rfind("tex_", 0) != 0) return false;
        it.customAsset = f->string;
    }
    clampDecorItem(it);
    return true;
}

}  // namespace

double normalizeAngleDeg(double a) {
    if (!std::isfinite(a)) return 0.0;
    a = std::fmod(a + 180.0, 360.0);
    if (a < 0.0) a += 360.0;
    return a - 180.0;
}

void clampDecorItem(DecorItem& it) {
    it.fx = std::isfinite(it.fx) ? std::clamp(it.fx, 0.0, 1.0) : 0.5;
    it.fy = std::isfinite(it.fy) ? std::clamp(it.fy, 0.0, 1.0) : 0.5;
    it.sizeDip = std::isfinite(it.sizeDip) ? std::clamp(it.sizeDip, kDecorMinSizeDip, kDecorMaxSizeDip) : 96.0;
    it.angleDeg = normalizeAngleDeg(it.angleDeg);
    if (int(it.sprite) < 0 || int(it.sprite) >= kSpriteKindCount) it.sprite = SpriteKind::GiftBox;
    it.variant = std::uint8_t(it.variant % std::max(1, spriteVariantCount(it.sprite)));
    it.monitor = clampUtf8(it.monitor, 64);
    if (!it.customAsset.empty() && (!isSafeManagedAssetId(it.customAsset) || it.customAsset.rfind("tex_", 0) != 0))
        it.customAsset.clear();
}

const DecorScene* findDecorScene(const DecorDocument& doc, std::string_view themeId) {
    for (const auto& s : doc.scenes)
        if (s.themeId == themeId) return &s;
    return nullptr;
}

DecorScene* decorSceneFor(DecorDocument& doc, std::string_view themeId) {
    for (auto& s : doc.scenes)
        if (s.themeId == themeId) return &s;
    if (doc.scenes.size() >= kMaxDecorScenes || !isSafeManagedAssetId(themeId)) return nullptr;
    doc.scenes.push_back({std::string(themeId), {}});
    return &doc.scenes.back();
}

std::uint32_t nextDecorItemId(const DecorScene& scene) {
    std::uint32_t m = 0;
    for (const auto& it : scene.items) m = std::max(m, it.id);
    return m + 1;
}

std::string serializeDecor(const DecorDocument& doc) {
    json::Value root;
    root.type = json::Value::Type::Object;
    root.object.emplace_back("schemaVersion", num(1));
    json::Value scenes;
    scenes.type = json::Value::Type::Array;
    for (const auto& s : doc.scenes) {
        if (s.items.empty()) continue;
        json::Value js;
        js.type = json::Value::Type::Object;
        js.object.emplace_back("theme", str(s.themeId));
        json::Value items;
        items.type = json::Value::Type::Array;
        for (const auto& it : s.items) {
            json::Value ji;
            ji.type = json::Value::Type::Object;
            ji.object.emplace_back("id", num(it.id));
            ji.object.emplace_back("sprite", num(int(it.sprite)));
            if (it.variant) ji.object.emplace_back("variant", num(it.variant));
            if (!it.customAsset.empty()) ji.object.emplace_back("texture", str(it.customAsset));
            if (!it.monitor.empty()) ji.object.emplace_back("monitor", str(it.monitor));
            ji.object.emplace_back("x", num(round4(it.fx)));
            ji.object.emplace_back("y", num(round4(it.fy)));
            ji.object.emplace_back("size", num(std::round(it.sizeDip * 10.0) / 10.0));
            ji.object.emplace_back("angle", num(std::round(it.angleDeg * 10.0) / 10.0));
            if (it.flipX) ji.object.emplace_back("flip", boolean(true));
            items.array.push_back(std::move(ji));
        }
        js.object.emplace_back("items", std::move(items));
        scenes.array.push_back(std::move(js));
    }
    root.object.emplace_back("scenes", std::move(scenes));
    return json::stringify(root, 2);
}

bool parseDecor(std::string_view text, DecorDocument& out, std::string& error) {
    out = {};
    if (text.size() > kMaxDecorFileBytes) { error = "decor file is larger than 1 MiB"; return false; }
    const json::ParseResult pr = json::parse(text, 16, kMaxDecorFileBytes);
    if (!pr.value) { error = pr.error; return false; }
    const json::Value& root = *pr.value;
    if (root.type != json::Value::Type::Object) { error = "root must be an object"; return false; }
    const auto* ver = root.find("schemaVersion");
    if (!ver || ver->type != json::Value::Type::Number || ver->number != 1.0) { error = "schemaVersion must be 1"; return false; }
    const auto* scenes = root.find("scenes");
    if (!scenes || scenes->type != json::Value::Type::Array) { error = "scenes must be an array"; return false; }
    for (const auto& js : scenes->array) {
        if (out.scenes.size() >= kMaxDecorScenes) break;
        if (js.type != json::Value::Type::Object) continue;
        const auto* theme = js.find("theme");
        const auto* items = js.find("items");
        if (!theme || theme->type != json::Value::Type::String || !isSafeManagedAssetId(theme->string)) continue;
        if (!items || items->type != json::Value::Type::Array) continue;
        if (findDecorScene(out, theme->string)) continue;  // the first one wins
        DecorScene s{theme->string, {}};
        for (const auto& ji : items->array) {
            if (s.items.size() >= kMaxDecorItemsPerTheme) break;
            DecorItem it;
            if (!readItem(ji, it)) continue;
            if (std::any_of(s.items.begin(), s.items.end(), [&](const DecorItem& o) { return o.id == it.id; })) continue;
            s.items.push_back(std::move(it));
        }
        if (!s.items.empty()) out.scenes.push_back(std::move(s));
    }
    return true;
}

PlacedDecor placeDecorItem(const DecorItem& it, const Rect& mb, double dpiScale) {
    return {mb.x + it.fx * mb.w, mb.y + it.fy * mb.h, it.sizeDip * dpiScale};
}

bool decorItemHit(const DecorItem& it, const Rect& mb, double dpiScale, double x, double y, double slackPx) {
    const PlacedDecor p = placeDecorItem(it, mb, dpiScale);
    const double a = -it.angleDeg * kPi / 180.0;  // into the item's own frame
    const double dx = x - p.cx, dy = y - p.cy;
    const double lx = dx * std::cos(a) - dy * std::sin(a), ly = dx * std::sin(a) + dy * std::cos(a);
    const double half = p.size * 0.5 * 0.86 + slackPx;  // sprites leave a margin inside their square
    return std::abs(lx) <= half && std::abs(ly) <= half;
}

void moveDecorItemTo(DecorItem& it, const Rect& mb, double x, double y) {
    if (mb.w <= 0 || mb.h <= 0) return;
    it.fx = std::clamp((x - mb.x) / mb.w, 0.0, 1.0);
    it.fy = std::clamp((y - mb.y) / mb.h, 0.0, 1.0);
}

}  // namespace mc::effects
