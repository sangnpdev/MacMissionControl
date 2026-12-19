#include "effects/effects_types.h"

#include <algorithm>
#include <cmath>
#include <cstring>

#include "config/json.h"

namespace mc::effects {

namespace {

EffectParams makeParams(double density, double size, double speed, double wind, double opacity, double glow,
                        bool collision, bool accum, bool cursor, double petalRatio = 0.55, double meltRate = 0.15,
                        double adhesion = 0.65) {
    EffectParams p;
    p.density = density;
    p.size = size;
    p.speed = speed;
    p.windStrength = wind;
    p.opacity = opacity;
    p.glow = glow;
    p.collision = collision;
    p.accumulation = accum;
    p.taskbarAccumulation = accum;
    p.cursorInteraction = cursor;
    p.petalRatio = petalRatio;
    p.meltRate = meltRate;
    p.adhesion = adhesion;
    return p;
}

const char* qualityToStr(QualityLevel q) {
    switch (q) {
    case QualityLevel::Auto: return "auto";
    case QualityLevel::High: return "high";
    case QualityLevel::Balanced: return "balanced";
    case QualityLevel::Low: return "low";
    }
    return "balanced";
}

bool parseQuality(std::string_view s, QualityLevel& out) {
    if (s == "auto") { out = QualityLevel::Auto; return true; }
    if (s == "high") { out = QualityLevel::High; return true; }
    if (s == "balanced") { out = QualityLevel::Balanced; return true; }
    if (s == "low") { out = QualityLevel::Low; return true; }
    return false;
}

const char* scopeToStr(MonitorScope s) {
    switch (s) {
    case MonitorScope::All: return "all";
    case MonitorScope::PrimaryOnly: return "primary";
    case MonitorScope::Selected: return "selected";
    }
    return "all";
}

bool parseScope(std::string_view s, MonitorScope& out) {
    if (s == "all") { out = MonitorScope::All; return true; }
    if (s == "primary") { out = MonitorScope::PrimaryOnly; return true; }
    if (s == "selected") { out = MonitorScope::Selected; return true; }
    return false;
}

const char* layeringToStr(WindowLayering l) {
    switch (l) {
    case WindowLayering::OverWindows: return "over";
    case WindowLayering::BehindWindows: return "behind";
    case WindowLayering::BehindFocused: return "behindFocused";
    }
    return "over";
}

bool parseLayering(std::string_view s, WindowLayering& out) {
    if (s == "over") { out = WindowLayering::OverWindows; return true; }
    if (s == "behind") { out = WindowLayering::BehindWindows; return true; }
    if (s == "behindFocused") { out = WindowLayering::BehindFocused; return true; }
    return false;
}

const char* triggerToStr(RuleTrigger t) {
    switch (t) {
    case RuleTrigger::TimeMorning: return "morning";
    case RuleTrigger::TimeEvening: return "evening";
    case RuleTrigger::TimeMidnight: return "midnight";
    case RuleTrigger::SeasonDecember: return "december";
    case RuleTrigger::FestivalChristmas: return "christmas";
    case RuleTrigger::FestivalTet: return "tet";
    case RuleTrigger::FestivalMidAutumn: return "midAutumn";
    case RuleTrigger::FestivalHalloween: return "halloween";
    case RuleTrigger::FestivalValentine: return "valentine";
    case RuleTrigger::FestivalNewYear: return "newYear";
    case RuleTrigger::UserBirthday: return "birthday";
    case RuleTrigger::WeatherRain: return "weatherRain";
    case RuleTrigger::WeatherSnow: return "weatherSnow";
    case RuleTrigger::ExplicitTaskDone: return "taskDone";
    }
    return "evening";
}

bool parseTrigger(std::string_view s, RuleTrigger& out) {
    if (s == "morning") { out = RuleTrigger::TimeMorning; return true; }
    if (s == "evening") { out = RuleTrigger::TimeEvening; return true; }
    if (s == "midnight") { out = RuleTrigger::TimeMidnight; return true; }
    if (s == "december") { out = RuleTrigger::SeasonDecember; return true; }
    if (s == "christmas") { out = RuleTrigger::FestivalChristmas; return true; }
    if (s == "tet") { out = RuleTrigger::FestivalTet; return true; }
    if (s == "midAutumn") { out = RuleTrigger::FestivalMidAutumn; return true; }
    if (s == "halloween") { out = RuleTrigger::FestivalHalloween; return true; }
    if (s == "valentine") { out = RuleTrigger::FestivalValentine; return true; }
    if (s == "newYear") { out = RuleTrigger::FestivalNewYear; return true; }
    if (s == "birthday") { out = RuleTrigger::UserBirthday; return true; }
    if (s == "weatherRain") { out = RuleTrigger::WeatherRain; return true; }
    if (s == "weatherSnow") { out = RuleTrigger::WeatherSnow; return true; }
    if (s == "taskDone") { out = RuleTrigger::ExplicitTaskDone; return true; }
    return false;
}

constexpr const char* kPersonalKindNames[] = {"birthday", "anniversary", "graduation", "countdown", "surprise"};

const char* personalKindToStr(PersonalEventKind k) {
    const auto i = std::size_t(k);
    return i < std::size(kPersonalKindNames) ? kPersonalKindNames[i] : "birthday";
}

bool parsePersonalKind(std::string_view s, PersonalEventKind& out) {
    for (std::size_t i = 0; i < std::size(kPersonalKindNames); ++i)
        if (s == kPersonalKindNames[i]) { out = PersonalEventKind(i); return true; }
    return false;
}

bool isIsoDate(std::string_view s) {
    if (s.size() != 10 || s[4] != '-' || s[7] != '-') return false;
    for (std::size_t i : {0u, 1u, 2u, 3u, 5u, 6u, 8u, 9u})
        if (s[i] < '0' || s[i] > '9') return false;
    const int m = (s[5] - '0') * 10 + (s[6] - '0');
    const int d = (s[8] - '0') * 10 + (s[9] - '0');
    return isValidMonthDay(m, d);
}

bool validFps(int fps) { return isSupportedFpsCap(fps); }

bool isFiniteInRange(double v, double lo, double hi) {
    return std::isfinite(v) && v >= lo && v <= hi;
}

json::Value jBool(bool b) { json::Value v; v.type = json::Value::Type::Bool; v.boolean = b; return v; }
json::Value jNum(double n) { json::Value v; v.type = json::Value::Type::Number; v.number = n; return v; }
json::Value jStr(std::string s) { json::Value v; v.type = json::Value::Type::String; v.string = std::move(s); return v; }
json::Value jArr() { json::Value v; v.type = json::Value::Type::Array; return v; }
json::Value jObj() { json::Value v; v.type = json::Value::Type::Object; return v; }

void put(json::Value& obj, std::string k, json::Value val) {
    obj.object.emplace_back(std::move(k), std::move(val));
}

json::Value paramsToJson(const EffectParams& p) {
    auto o = jObj();
    put(o, "density", jNum(p.density));
    put(o, "size", jNum(p.size));
    put(o, "speed", jNum(p.speed));
    put(o, "windStrength", jNum(p.windStrength));
    put(o, "windDirection", jNum(p.windDirection));
    put(o, "gravity", jNum(p.gravity));
    put(o, "opacity", jNum(p.opacity));
    put(o, "glow", jNum(p.glow));
    put(o, "maxDepthDip", jNum(p.maxDepthDip));
    put(o, "meltRate", jNum(p.meltRate));
    put(o, "adhesion", jNum(p.adhesion));
    put(o, "petalRatio", jNum(p.petalRatio));
    put(o, "cursorRadiusDip", jNum(p.cursorRadiusDip));
    put(o, "cursorStrength", jNum(p.cursorStrength));
    put(o, "tintRgb", jNum(double(p.tintRgb)));
    put(o, "collision", jBool(p.collision));
    put(o, "accumulation", jBool(p.accumulation));
    put(o, "taskbarAccumulation", jBool(p.taskbarAccumulation));
    put(o, "cursorInteraction", jBool(p.cursorInteraction));
    put(o, "flashOptIn", jBool(p.flashOptIn));
    if (!p.customTextureId.empty()) put(o, "customTextureId", jStr(p.customTextureId));
    if (p.style != 0) put(o, "style", jNum(double(p.style)));
    put(o, "shootingRatio", jNum(p.shootingRatio));
    return o;
}

json::Value layerToJson(const EffectLayerConfig& l) {
    auto o = jObj();
    put(o, "effectId", jStr(effectCode(l.effectId)));
    put(o, "enabled", jBool(l.enabled));
    put(o, "params", paramsToJson(l.params));
    return o;
}

json::Value presetToJsonValue(const EffectsPreset& pr) {
    auto o = jObj();
    put(o, "schemaVersion", jNum(double(pr.schemaVersion)));
    put(o, "id", jStr(pr.id));
    put(o, "name", jStr(pr.name));
    auto layers = jArr();
    for (const auto& l : pr.layers) layers.array.push_back(layerToJson(l));
    put(o, "layers", std::move(layers));
    auto render = jObj();
    put(render, "fpsLimit", jNum(double(pr.fpsLimit)));
    put(render, "quality", jStr(qualityToStr(pr.quality)));
    put(o, "render", std::move(render));
    return o;
}

void parseParams(const json::Value& o, const std::string& path, EffectParams& out, std::vector<std::string>& errs) {
    if (o.type != json::Value::Type::Object) { errs.push_back(path + " must be an object"); return; }
    static constexpr const char* kAllowed[] = {
        "density", "size", "speed", "windStrength", "windDirection", "gravity", "opacity", "glow",
        "maxDepthDip", "meltRate", "adhesion", "petalRatio", "cursorRadiusDip", "cursorStrength",
        "tintRgb", "collision", "accumulation", "taskbarAccumulation", "cursorInteraction",
        "flashOptIn", "customTextureId", "fallSpeed", "style", "shootingRatio"
    };
    for (const auto& [k, v] : o.object) {
        bool ok = false;
        for (const char* a : kAllowed) ok = ok || k == a;
        if (!ok) { errs.push_back("unknown key " + path + "." + k); continue; }
        auto num = [&](double& dst, double lo, double hi) {
            if (v.type != json::Value::Type::Number || !isFiniteInRange(v.number, lo, hi))
                errs.push_back(path + "." + k + " out of range [" + std::to_string(lo) + ", " + std::to_string(hi) + "]");
            else dst = v.number;
        };
        auto bol = [&](bool& dst) {
            if (v.type != json::Value::Type::Bool) errs.push_back(path + "." + k + " must be boolean");
            else dst = v.boolean;
        };
        if (k == "density") num(out.density, 0.0, 1.0);
        else if (k == "size") num(out.size, 0.1, 2.0);
        else if (k == "speed" || k == "fallSpeed") num(out.speed, 0.1, 2.0);
        else if (k == "windStrength") num(out.windStrength, 0.0, 1.0);
        else if (k == "windDirection") num(out.windDirection, -1.0, 1.0);
        else if (k == "gravity") num(out.gravity, 0.0, 2.0);
        else if (k == "opacity") num(out.opacity, 0.05, 1.0);
        else if (k == "glow") num(out.glow, 0.0, 1.0);
        else if (k == "maxDepthDip") num(out.maxDepthDip, 2.0, kHardMaxSnowDepthDip);
        else if (k == "meltRate") num(out.meltRate, 0.0, 1.0);
        else if (k == "adhesion") num(out.adhesion, 0.0, 1.0);
        else if (k == "petalRatio") num(out.petalRatio, 0.0, 1.0);
        else if (k == "cursorRadiusDip") num(out.cursorRadiusDip, 24.0, 320.0);
        else if (k == "cursorStrength") num(out.cursorStrength, -1.0, 1.0);
        else if (k == "shootingRatio") num(out.shootingRatio, 0.0, 1.0);
        else if (k == "style") {
            if (v.type != json::Value::Type::Number || !isFiniteInRange(v.number, 0.0, 255.0) || v.number != double(int(v.number)))
                errs.push_back(path + ".style must be an integer 0..255");
            else out.style = std::uint8_t(v.number);
        }
        else if (k == "tintRgb") {
            if (v.type != json::Value::Type::Number || !isFiniteInRange(v.number, 0.0, 16777215.0))
                errs.push_back(path + ".tintRgb must be 0..16777215");
            else out.tintRgb = std::uint32_t(v.number);
        }
        else if (k == "collision") bol(out.collision);
        else if (k == "accumulation") bol(out.accumulation);
        else if (k == "taskbarAccumulation") bol(out.taskbarAccumulation);
        else if (k == "cursorInteraction") bol(out.cursorInteraction);
        else if (k == "flashOptIn") bol(out.flashOptIn);
        else if (k == "customTextureId") {
            if (v.type != json::Value::Type::String || (!v.string.empty() && !isSafeManagedAssetId(v.string)))
                errs.push_back(path + ".customTextureId is invalid or unsafe");
            else out.customTextureId = v.string;
        }
    }
}

void parseLayers(const json::Value& arr, const std::string& path, std::vector<EffectLayerConfig>& out, std::vector<std::string>& errs) {
    if (arr.type != json::Value::Type::Array) { errs.push_back(path + " must be an array"); return; }
    if (arr.array.size() > kMaxPresetLayers) {
        errs.push_back(path + " exceeds maximum of " + std::to_string(kMaxPresetLayers) + " layers");
        return;
    }
    out.clear();
    for (std::size_t i = 0; i < arr.array.size(); ++i) {
        const auto& elem = arr.array[i];
        const std::string ep = path + "[" + std::to_string(i) + "]";
        if (elem.type != json::Value::Type::Object) { errs.push_back(ep + " must be an object"); continue; }
        for (const auto& [k, _] : elem.object)
            if (k != "effectId" && k != "enabled" && k != "params")
                errs.push_back("unknown key " + ep + "." + k);
        const auto* idVal = elem.find("effectId");
        if (!idVal || idVal->type != json::Value::Type::String) { errs.push_back(ep + ".effectId must be a string"); continue; }
        const auto id = parseEffectId(idVal->string);
        if (!id) { errs.push_back(ep + ".effectId unknown: " + idVal->string); continue; }
        EffectLayerConfig layer;
        layer.effectId = *id;
        layer.params = descriptorOf(*id).defaults;
        if (const auto* en = elem.find("enabled")) {
            if (en->type != json::Value::Type::Bool) errs.push_back(ep + ".enabled must be boolean");
            else layer.enabled = en->boolean;
        }
        if (const auto* pr = elem.find("params")) parseParams(*pr, ep + ".params", layer.params, errs);
        if (layer.params.style >= styleCountOf(layer.effectId)) errs.push_back(ep + ".params.style out of range for " + idVal->string);
        out.push_back(std::move(layer));
    }
}

void parsePresetObj(const json::Value& o, const std::string& path, EffectsPreset& out, std::vector<std::string>& errs) {
    if (o.type != json::Value::Type::Object) { errs.push_back(path + " must be an object"); return; }
    for (const auto& [k, _] : o.object) {
        if (k != "schemaVersion" && k != "id" && k != "name" && k != "layers" && k != "render" && k != "scope")
            errs.push_back("unknown key " + path + "." + k);
    }
    if (const auto* sv = o.find("schemaVersion")) {
        // Version 1 presets read as version 2: every field they can hold means the same.
        if (sv->type != json::Value::Type::Number || (sv->number != 1.0 && sv->number != double(kEffectsSchemaVersion)))
            errs.push_back(path + ".schemaVersion must be 1 or 2");
    }
    if (const auto* id = o.find("id")) {
        if (id->type != json::Value::Type::String || id->string.empty() || id->string.size() > kMaxStringLen)
            errs.push_back(path + ".id must be a non-empty string <= 256 chars");
        else out.id = id->string;
    } else errs.push_back(path + ".id is required");

    if (const auto* nm = o.find("name")) {
        if (nm->type != json::Value::Type::String || nm->string.empty() || nm->string.size() > kMaxStringLen)
            errs.push_back(path + ".name must be a non-empty string <= 256 chars");
        else out.name = nm->string;
    } else errs.push_back(path + ".name is required");

    if (const auto* ly = o.find("layers")) parseLayers(*ly, path + ".layers", out.layers, errs);
    else errs.push_back(path + ".layers is required");

    if (const auto* rn = o.find("render")) {
        if (rn->type != json::Value::Type::Object) errs.push_back(path + ".render must be an object");
        else {
            for (const auto& [k, v] : rn->object) {
                if (k == "fpsLimit") {
                    if (v.type != json::Value::Type::Number || !validFps(int(v.number)))
                        errs.push_back(path + ".render.fpsLimit must be 30, 60, 120, 144, 180, or 240");
                    else out.fpsLimit = int(v.number);
                } else if (k == "quality") {
                    if (v.type != json::Value::Type::String || !parseQuality(v.string, out.quality))
                        errs.push_back(path + ".render.quality invalid");
                } else {
                    errs.push_back("unknown key " + path + ".render." + k);
                }
            }
        }
    }
}

}  // namespace

const std::vector<EffectDescriptor>& effectCatalog() {
    static const std::vector<EffectDescriptor> kCatalog = {
        // A. Seasonal (E01-E06)
        {EffectId::E01_WinterSnow, "E01", "Winter Snow", "Winter Snow", "Natural drifting snowflakes forming irregular snowbanks on window edges and taskbar, shedding on fast moves and melting over time.", EffectCategory::Seasonal, EffectPriority::P0,
         CapParticles | CapCollision | CapAccumulation | CapMelt | CapWind | CapCursor, makeParams(0.50, 0.55, 0.45, 0.22, 0.88, 0.15, true, true, true, 0.5, 0.12, 0.72)},
        {EffectId::E02_GoldenMai, "E02", "Golden Mai", "Golden Mai (Hoa Mai Vang)", "Signature Vietnamese Tet Ochna integerrima five-petal yellow blossoms with golden-orange stamens and loose petals settling on ledges.", EffectCategory::Seasonal, EffectPriority::P0,
         CapParticles | CapCollision | CapAccumulation | CapWind | CapCursor | CapLighting, makeParams(0.42, 0.65, 0.42, 0.25, 0.92, 0.22, true, true, true, 0.48, 0.10, 0.62)},
        {EffectId::E03_PeachBlossom, "E03", "Peach Blossom", "Peach Blossom (Hoa Dao)", "Vietnamese Tet coral-pink peach blossoms and pointed loose petals with airy narrow flutter and sparse edge settling.", EffectCategory::Seasonal, EffectPriority::P0,
         CapParticles | CapCollision | CapAccumulation | CapWind | CapCursor, makeParams(0.42, 0.60, 0.40, 0.28, 0.90, 0.14, true, true, true, 0.45, 0.14, 0.50)},
        {EffectId::E04_Sakura, "E04", "Sakura", "Sakura (Cherry Blossom)", "Notched blush-pink cherry petals with pronounced horizontal oscillation and gentle drift.", EffectCategory::Seasonal, EffectPriority::P0,
         CapParticles | CapCollision | CapAccumulation | CapWind | CapCursor, makeParams(0.45, 0.55, 0.38, 0.30, 0.88, 0.12, true, true, true, 0.25, 0.16, 0.48)},
        {EffectId::E05_SummerBreeze, "E05", "Summer Breeze", "Summer Breeze", "Warm corner sunlight glow with drifting golden dust motes and gentle breeze.", EffectCategory::Seasonal, EffectPriority::P1,
         CapParticles | CapWind | CapLighting, makeParams(0.30, 0.45, 0.32, 0.35, 0.55, 0.45, false, false, true)},
        {EffectId::E06_AutumnLeaves, "E06", "Autumn Leaves", "Autumn Leaves", "Distinct maple, oak, ginkgo, and birch leaves tumbling in gold, amber, and crimson, stacking and sliding along ledges.", EffectCategory::Seasonal, EffectPriority::P0,
         CapParticles | CapCollision | CapAccumulation | CapWind | CapCursor, makeParams(0.38, 0.72, 0.48, 0.32, 0.92, 0.08, true, true, true, 0.5, 0.08, 0.58)},

        // B. Weather (E07-E12)
        {EffectId::E07_Rain, "E07", "Rain", "Rain", "Slanted rain streaks, ledge splashes, and volume-merging stylized water droplets sliding down exposed window borders.", EffectCategory::Weather, EffectPriority::P1,
         CapParticles | CapCollision | CapAccumulation | CapWind, makeParams(0.55, 0.50, 0.85, 0.30, 0.72, 0.10, true, true, false, 0.5, 0.28, 0.40)},
        {EffectId::E08_Frost, "E08", "Frost", "Frost", "Delicate branching ice crystals creeping organically from exposed window corners and borders without obscuring content.", EffectCategory::Weather, EffectPriority::P1,
         CapAccumulation | CapMelt | CapLighting, makeParams(0.50, 0.55, 0.35, 0.0, 0.75, 0.22, false, true, false, 0.5, 0.10, 0.95)},
        {EffectId::E09_Fog, "E09", "Fog", "Fog", "Soft low-lying mist drifting gently along the bottom display edge and taskbar.", EffectCategory::Weather, EffectPriority::P2,
         CapWind | CapLighting, makeParams(0.45, 0.60, 0.28, 0.25, 0.45, 0.15, false, false, false)},
        {EffectId::E10_Thunderstorm, "E10", "Thunderstorm", "Thunderstorm", "Gusty rain with optional muted single lightning glow (flashes disabled by default and blocked under Reduce Motion).", EffectCategory::Weather, EffectPriority::P2,
         CapParticles | CapCollision | CapAccumulation | CapWind | CapLighting | CapFlashesOptIn, makeParams(0.70, 0.55, 0.95, 0.55, 0.78, 0.25, true, true, false)},
        {EffectId::E11_Hail, "E11", "Hail", "Hail", "Heavy pale ice pellets bouncing with damped restitution off exposed window edges and taskbar.", EffectCategory::Weather, EffectPriority::P2,
         CapParticles | CapCollision | CapWind, makeParams(0.45, 0.48, 0.95, 0.25, 0.85, 0.10, true, false, false)},
        {EffectId::E12_Rainbow, "E12", "Rainbow", "Rainbow", "Subtle translucent spectral arc softly fading across the upper corner without desktop pixel capture.", EffectCategory::Weather, EffectPriority::P2,
         CapLighting, makeParams(0.40, 0.70, 0.25, 0.0, 0.38, 0.35, false, false, false)},

        // C. Ambient (E13-E20)
        {EffectId::E13_Fireflies, "E13", "Fireflies", "Fireflies", "Warm yellow-green drifting lights pulsing asynchronously with gentle cursor avoidance.", EffectCategory::Ambient, EffectPriority::P0,
         CapParticles | CapLighting | CapCursor, makeParams(0.32, 0.50, 0.30, 0.10, 0.85, 0.75, false, false, true)},
        {EffectId::E14_Stardust, "E14", "Stardust", "Stardust", "Fine twinkling star points and occasional smooth shooting star streaks.", EffectCategory::Ambient, EffectPriority::P0,
         CapParticles | CapLighting, makeParams(0.38, 0.45, 0.28, 0.05, 0.78, 0.65, false, false, false)},
        {EffectId::E15_Aurora, "E15", "Aurora", "Aurora", "Flowing emerald and violet translucent ribbons along upper screen edges.", EffectCategory::Ambient, EffectPriority::P2,
         CapLighting, makeParams(0.45, 0.65, 0.28, 0.15, 0.48, 0.55, false, false, false)},
        {EffectId::E16_Embers, "E16", "Embers", "Embers", "Warm amber sparks rising with gentle turbulence and fading naturally.", EffectCategory::Ambient, EffectPriority::P1,
         CapParticles | CapWind | CapLighting, makeParams(0.36, 0.48, 0.45, 0.20, 0.85, 0.72, false, false, true)},
        {EffectId::E17_Bubbles, "E17", "Bubbles", "Bubbles", "Translucent iridescent soap bubbles rising with buoyant wobble, bouncing off edges and popping near the cursor.", EffectCategory::Ambient, EffectPriority::P1,
         CapParticles | CapCollision | CapCursor | CapLighting, makeParams(0.32, 0.65, 0.35, 0.15, 0.68, 0.35, true, false, true)},
        {EffectId::E18_Underwater, "E18", "Underwater", "Underwater", "Deep oceanic blue ambience, rising bubbles, and luminous drifting sea-life silhouettes.", EffectCategory::Ambient, EffectPriority::P2,
         CapParticles | CapEntities | CapLighting, makeParams(0.38, 0.60, 0.32, 0.12, 0.52, 0.42, false, false, true)},
        {EffectId::E19_MagicDust, "E19", "Magic Dust", "Magic Dust", "Luminous arcane motes softly orbiting and swirling around the pointer without recording input.", EffectCategory::Ambient, EffectPriority::P2,
         CapParticles | CapCursor | CapLighting, makeParams(0.40, 0.48, 0.35, 0.10, 0.80, 0.70, false, false, true)},
        {EffectId::E20_DigitalRain, "E20", "Digital Rain", "Digital Rain", "Original synthetic falling glyph columns with soft luminous trails (zero user input).", EffectCategory::Ambient, EffectPriority::P2,
         CapParticles | CapLighting, makeParams(0.42, 0.55, 0.58, 0.0, 0.68, 0.48, false, false, false)},

        // D. Living Desktop (E21-E25)
        {EffectId::E21_DesktopPets, "E21", "Desktop Pets", "Desktop Pets", "Small original cats and dogs walking, napping, and hopping safely across exposed window ledges and taskbar.", EffectCategory::LivingDesktop, EffectPriority::P3,
         CapEntities | CapCollision | CapCursor, makeParams(0.35, 0.70, 0.45, 0.0, 0.95, 0.0, true, false, true)},
        {EffectId::E22_LivingNature, "E22", "Living Nature", "Living Nature", "Bounded organic vines, leaves, and tiny buds growing along exposed window borders.", EffectCategory::LivingDesktop, EffectPriority::P3,
         CapEntities | CapAccumulation | CapWind, makeParams(0.45, 0.60, 0.30, 0.18, 0.85, 0.05, false, true, false)},
        {EffectId::E23_BloomingMai, "E23", "Blooming Mai", "Blooming Mai (Canh Mai No)", "Vietnamese mai branch anchored to visible window corners with buds gradually blooming into five-petal golden flowers.", EffectCategory::LivingDesktop, EffectPriority::P2,
         CapEntities | CapParticles | CapWind | CapLighting, makeParams(0.45, 0.70, 0.35, 0.18, 0.92, 0.20, false, false, false)},
        {EffectId::E24_Butterflies, "E24", "Butterflies", "Butterflies", "Original animated butterflies steering across the desktop, perching on exposed ledges, and fluttering away from the cursor.", EffectCategory::LivingDesktop, EffectPriority::P3,
         CapEntities | CapCollision | CapCursor, makeParams(0.35, 0.65, 0.48, 0.15, 0.92, 0.10, true, false, true)},
        {EffectId::E25_MiniatureWorld, "E25", "Miniature World", "Miniature World", "Tiny original penguins and snowmen inhabiting exposed window edges and taskbar.", EffectCategory::LivingDesktop, EffectPriority::P3,
         CapEntities | CapCollision, makeParams(0.35, 0.68, 0.40, 0.0, 0.95, 0.0, true, false, false)},

        // E. Festive (E26-E32)
        {EffectId::E26_VietnameseTet, "E26", "Vietnamese Tet", "Vietnamese Tet (Tet Nguyen Dan)", "Festive Lunar New Year combining Golden Mai, Peach Blossom, swaying red lanterns, and warm golden glow.", EffectCategory::Festive, EffectPriority::P1,
         CapParticles | CapCollision | CapAccumulation | CapEntities | CapWind | CapLighting | CapCursor, makeParams(0.48, 0.65, 0.42, 0.22, 0.90, 0.35, true, true, true, 0.55, 0.12, 0.60)},
        {EffectId::E27_MidAutumn, "E27", "Mid-Autumn", "Mid-Autumn (Den Ong Sao)", "Vietnamese star lanterns (den ong sao), soft harvest moonlight, and warm drifting motes.", EffectCategory::Festive, EffectPriority::P2,
         CapParticles | CapEntities | CapWind | CapLighting, makeParams(0.42, 0.68, 0.32, 0.15, 0.88, 0.48, false, false, false)},
        {EffectId::E28_Christmas, "E28", "Christmas", "Christmas", "Winter snowbanks, corner frost, and gentle warm festive lights along exposed ledges (non-flashing).", EffectCategory::Festive, EffectPriority::P2,
         CapParticles | CapCollision | CapAccumulation | CapMelt | CapWind | CapLighting, makeParams(0.48, 0.58, 0.42, 0.18, 0.88, 0.35, true, true, true)},
        {EffectId::E29_NewYear, "E29", "New Year", "New Year", "Finite celebratory confetti shower and golden sparkles with rate limiting.", EffectCategory::Festive, EffectPriority::P2,
         CapParticles | CapBurst | CapWind | CapLighting, makeParams(0.55, 0.60, 0.55, 0.18, 0.92, 0.40, true, false, false)},
        {EffectId::E30_Halloween, "E30", "Halloween", "Halloween", "Drifting autumn leaves, low spooky mist, and tiny original pumpkins resting on exposed ledges.", EffectCategory::Festive, EffectPriority::P2,
         CapParticles | CapCollision | CapAccumulation | CapEntities | CapWind | CapLighting, makeParams(0.42, 0.65, 0.45, 0.25, 0.85, 0.28, true, true, true)},
        {EffectId::E31_ValentinesDay, "E31", "Valentine's Day", "Valentine's Day", "Soft rose petals, tiny floating hearts, and gentle warm blush glow.", EffectCategory::Festive, EffectPriority::P2,
         CapParticles | CapCollision | CapAccumulation | CapWind | CapLighting, makeParams(0.40, 0.58, 0.36, 0.20, 0.85, 0.25, true, true, true)},
        {EffectId::E32_Birthday, "E32", "Birthday", "Birthday", "Original floating balloons and finite confetti burst on manual or user-configured birthday.", EffectCategory::Festive, EffectPriority::P2,
         CapParticles | CapEntities | CapBurst | CapWind, makeParams(0.45, 0.68, 0.42, 0.12, 0.92, 0.20, false, false, false)},

        // F. Window Motion (E33-E41)
        {EffectId::E33_WindowTrail, "E33", "Window Trail", "Window Trail", "Geometry-only fading translucent motion outlines behind rapidly moved windows (zero pixel capture).", EffectCategory::WindowMotion, EffectPriority::P2,
         CapWindowMotion | CapLighting, makeParams(0.50, 0.50, 0.60, 0.0, 0.55, 0.35, false, false, false)},
        {EffectId::E34_FocusGlow, "E34", "Focus Glow", "Focus Glow", "Subtle rounded translucent accent glow framing the currently focused eligible window.", EffectCategory::WindowMotion, EffectPriority::P1,
         CapWindowMotion | CapLighting, makeParams(0.50, 0.55, 0.50, 0.0, 0.72, 0.55, false, false, false)},
        {EffectId::E35_WindowRipple, "E35", "Window Ripple", "Window Ripple", "Short soft expanding ring triggered by eligible window focus or snap transitions.", EffectCategory::WindowMotion, EffectPriority::P2,
         CapWindowMotion | CapLighting, makeParams(0.50, 0.60, 0.60, 0.0, 0.62, 0.45, false, false, false)},
        {EffectId::E36_ParticleDissolve, "E36", "Particle Dissolve", "Particle Dissolve", "Abstract synthetic particle burst within last known geometry outline on window close/minimize (zero pixel capture).", EffectCategory::WindowMotion, EffectPriority::P2,
         CapParticles | CapWindowMotion | CapBurst, makeParams(0.55, 0.50, 0.65, 0.0, 0.85, 0.45, false, false, false)},
        {EffectId::E37_MagneticSnap, "E37", "Magnetic Snap", "Magnetic Snap", "Brief luminous seam highlight when a window snaps cleanly to a monitor work-area edge or quadrant.", EffectCategory::WindowMotion, EffectPriority::P2,
         CapWindowMotion | CapLighting, makeParams(0.50, 0.55, 0.60, 0.0, 0.78, 0.60, false, false, false)},
        {EffectId::E38_ElasticWindow, "E38", "Elastic Window (POC)", "Elastic Window [POC Proxy]", "Geometry-only elastic translucent frame proxy responding to drag acceleration (does not deform foreign pixels).", EffectCategory::WindowMotion, EffectPriority::POC,
         CapWindowMotion | CapPocProxy, makeParams(0.45, 0.55, 0.60, 0.0, 0.50, 0.30, false, false, false)},
        {EffectId::E39_SpringAnimation, "E39", "Spring Animation (POC)", "Spring Animation [POC Proxy]", "Spring-eased geometry highlight proxy following window move/snap targets smoothly.", EffectCategory::WindowMotion, EffectPriority::POC,
         CapWindowMotion | CapPocProxy, makeParams(0.45, 0.55, 0.60, 0.0, 0.50, 0.30, false, false, false)},
        {EffectId::E40_SmoothResize, "E40", "Smooth Resize (POC)", "Smooth Resize [POC Proxy]", "Damped corner/edge decoration guide during live window resizing without delaying native resize.", EffectCategory::WindowMotion, EffectPriority::POC,
         CapWindowMotion | CapPocProxy, makeParams(0.45, 0.55, 0.60, 0.0, 0.52, 0.30, false, false, false)},
        {EffectId::E41_WorkspaceTransition, "E41", "Workspace Transition (POC)", "Workspace Transition [POC Proxy]", "Subtle translucent directional veil on verified Virtual Desktop switches with strict desktop isolation.", EffectCategory::WindowMotion, EffectPriority::POC,
         CapWindowMotion | CapLighting | CapPocProxy, makeParams(0.45, 0.60, 0.55, 0.0, 0.42, 0.25, false, false, false)},

        // G. Cursor Effects (E42-E45)
        {EffectId::E42_CursorTrail, "E42", "Cursor Trail", "Cursor Trail", "Ephemeral fading pointer ribbon and sparkles using a volatile short-lived ring buffer (never persisted).", EffectCategory::Cursor, EffectPriority::P1,
         CapParticles | CapCursor | CapLighting, makeParams(0.50, 0.50, 0.55, 0.0, 0.78, 0.55, false, false, true)},
        {EffectId::E43_ClickRipple, "E43", "Click Ripple", "Click Ripple", "Expanding translucent ring at non-blocking Raw Input click locations (zero history or interception).", EffectCategory::Cursor, EffectPriority::P1,
         CapCursor | CapLighting, makeParams(0.50, 0.55, 0.65, 0.0, 0.72, 0.45, false, false, true)},
        {EffectId::E44_ParticleAttraction, "E44", "Particle Attraction", "Particle Attraction", "Soft radial attraction or repulsion field around the pointer affecting active environmental particles.", EffectCategory::Cursor, EffectPriority::P1,
         CapCursor, makeParams(0.50, 0.50, 0.50, 0.0, 0.70, 0.20, false, false, true)},
        {EffectId::E45_CursorSpotlight, "E45", "Cursor Spotlight", "Cursor Spotlight", "Opt-in presentation spotlight softly illuminating the area around the cursor with modest outer dimming.", EffectCategory::Cursor, EffectPriority::P1,
         CapCursor | CapLighting, makeParams(0.50, 0.75, 0.50, 0.0, 0.38, 0.40, false, false, true)},

        // H. Event Themes building blocks (E46-E57, 26-EVENT-THEMES.md). Off unless a theme or the user turns them on.
        {EffectId::E46_Fireworks, "E46", "Fireworks", "Fireworks (Phao hoa)", "Rockets rise and open into soft glowing bursts that fade slowly; at most three bursts a second per display, never a screen flash.", EffectCategory::Festive, EffectPriority::P2,
         CapParticles | CapBurst | CapLighting, makeParams(0.45, 1.0, 1.0, 0.0, 0.92, 0.75, false, false, false)},
        {EffectId::E47_SkyLanterns, "E47", "Sky Lanterns", "Sky Lanterns (Den troi)", "Warm paper or star lanterns rising slowly with a gentle sway and a soft glow, fading high above.", EffectCategory::Festive, EffectPriority::P2,
         CapParticles | CapLighting | CapWind, makeParams(0.40, 1.0, 0.7, 0.15, 0.92, 0.65, false, false, false)},
        {EffectId::E48_WaterLanterns, "E48", "Water Lanterns", "Water Lanterns (Hoa dang)", "Lotus and candle lanterns drifting on a calm strip of water along the bottom of the screen.", EffectCategory::Festive, EffectPriority::P2,
         CapEntities | CapLighting, makeParams(0.45, 1.0, 0.6, 0.0, 0.92, 0.7, false, false, false)},
        {EffectId::E49_ThemedDrift, "E49", "Themed Drift", "Themed Drift (Vat roi theo chu de)", "Lucky envelopes, lotus petals, bamboo leaves, clovers, coins, feathers and more, each with its own weight and flutter, settling on window ledges.", EffectCategory::Ambient, EffectPriority::P2,
         CapParticles | CapCollision | CapAccumulation | CapWind | CapCursor, makeParams(0.40, 1.0, 0.8, 0.2, 0.95, 0.3, true, true, true)},
        {EffectId::E50_Flyers, "E50", "Flyers", "Flyers (Vat bay ngang)", "Doves, paper planes, bats, ghosts, Lac birds, a reindeer sleigh, golden carp, jellyfish or a sky whale gliding across the screen.", EffectCategory::LivingDesktop, EffectPriority::P2,
         CapEntities | CapCursor, makeParams(0.40, 1.0, 1.0, 0.0, 0.92, 0.2, false, false, true)},
        {EffectId::E51_LedgeDecor, "E51", "Ledge Decor", "Ledge Decor (Trang tri mep cua so)", "Flags, wish strips, oil lamps, candles, garlands, eggs, sprouts and crystals standing on the top edges of visible windows.", EffectCategory::LivingDesktop, EffectPriority::P2,
         CapEntities | CapCollision, makeParams(0.45, 1.0, 1.0, 0.0, 0.95, 0.4, true, false, false)},
        {EffectId::E52_Walkers, "E52", "Walkers", "Walkers (Sinh vat di tren mep)", "A rabbit, small pixel creatures or a dragon boat moving along window ledges and the water line.", EffectCategory::LivingDesktop, EffectPriority::P2,
         CapEntities | CapCollision | CapCursor, makeParams(0.40, 1.0, 1.0, 0.0, 0.95, 0.0, true, false, true)},
        {EffectId::E53_SkyBackdrop, "E53", "Sky Backdrop", "Sky Backdrop (Thien the)", "A full moon, blood moon, eclipse, Milky Way, orbiting planets, a black hole, a bronze drum motif, old-style clouds, golden hour or a halo.", EffectCategory::Ambient, EffectPriority::P2,
         CapLighting, makeParams(0.5, 1.0, 0.5, 0.0, 0.85, 0.6, false, false, false)},
        {EffectId::E54_ScreenAtmosphere, "E54", "Screen Atmosphere", "Screen Atmosphere (Lop khong khi)", "Faint tinted mist, VHS scanlines, neon edges, a rainbow ribbon, data waves or ocean shimmer, never brighter than 15 %.", EffectCategory::Weather, EffectPriority::P2,
         CapLighting | CapFlashesOptIn, makeParams(0.5, 1.0, 0.5, 0.0, 0.6, 0.5, false, false, false)},
        {EffectId::E55_TextBanner, "E55", "Text Banner", "Text Banner (Loi chuc)", "A soft countdown or greeting at the top of the screen, drawn from pre-rendered glyphs.", EffectCategory::Festive, EffectPriority::P2,
         CapLighting, makeParams(0.5, 1.0, 0.5, 0.0, 0.92, 0.5, false, false, false)},
        {EffectId::E56_QuantumLinks, "E56", "Quantum Links", "Quantum Links", "Drifting energy points joined by faint light links when they come close.", EffectCategory::Ambient, EffectPriority::P2,
         CapParticles | CapCursor | CapLighting, makeParams(0.45, 1.0, 0.6, 0.0, 0.85, 0.5, false, false, true)},
        {EffectId::E57_MusicPulse, "E57", "Music Pulse", "Music Pulse (Theo nhac)", "Light motes that swell with the loudness of what is playing, read from the system output level meter (no audio is captured).", EffectCategory::Ambient, EffectPriority::P2,
         CapParticles | CapLighting, makeParams(0.5, 1.0, 0.8, 0.0, 0.9, 0.6, false, false, false)},
    };
    return kCatalog;
}

int styleCountOf(EffectId id) {
    switch (id) {
    case EffectId::E07_Rain: return int(RainStyle::Count);
    case EffectId::E20_DigitalRain: return int(DigitalRainStyle::Count);
    case EffectId::E46_Fireworks: return int(FireworkStyle::Count);
    case EffectId::E47_SkyLanterns: return int(SkyLanternStyle::Count);
    case EffectId::E48_WaterLanterns: return int(WaterLanternStyle::Count);
    case EffectId::E49_ThemedDrift: return int(DriftStyle::Count);
    case EffectId::E50_Flyers: return int(FlyerStyle::Count);
    case EffectId::E51_LedgeDecor: return int(DecorStyle::Count);
    case EffectId::E52_Walkers: return int(WalkerStyle::Count);
    case EffectId::E53_SkyBackdrop: return int(BackdropStyle::Count);
    case EffectId::E54_ScreenAtmosphere: return int(AtmosphereStyle::Count);
    case EffectId::E55_TextBanner: return int(BannerStyle::Count);
    default: return 1;
    }
}

std::string clampUtf8(std::string_view text, std::size_t maxBytes) {
    std::string out;
    out.reserve(std::min(text.size(), maxBytes));
    std::size_t i = 0;
    while (i < text.size()) {
        const unsigned char c = static_cast<unsigned char>(text[i]);
        std::size_t len = c < 0x80 ? 1 : (c >> 5) == 0x6 ? 2 : (c >> 4) == 0xE ? 3 : (c >> 3) == 0x1E ? 4 : 0;
        if (len == 0 || i + len > text.size()) { ++i; continue; }  // stray or truncated byte: drop it
        bool ok = true;
        for (std::size_t k = 1; k < len; ++k)
            ok = ok && (static_cast<unsigned char>(text[i + k]) & 0xC0) == 0x80;
        if (!ok) { ++i; continue; }
        if (len == 1 && (c < 0x20 || c == 0x7F)) { ++i; continue; }  // control characters
        if (out.size() + len > maxBytes) break;
        out.append(text.substr(i, len));
        i += len;
    }
    return out;
}

bool isValidMonthDay(int month, int day) {
    static constexpr int kDays[] = {31, 29, 31, 30, 31, 30, 31, 31, 30, 31, 30, 31};
    return month >= 1 && month <= 12 && day >= 1 && day <= kDays[month - 1];
}

const EffectDescriptor& descriptorOf(EffectId id) {
    const auto& cat = effectCatalog();
    const std::size_t idx = std::size_t(id) - 1;
    if (idx < cat.size()) return cat[idx];
    return cat.front();
}

std::optional<EffectId> parseEffectId(std::string_view code) {
    for (const auto& d : effectCatalog())
        if (code == d.code) return d.id;
    return std::nullopt;
}

const char* effectCode(EffectId id) { return descriptorOf(id).code; }

const char* categoryName(EffectCategory c) {
    switch (c) {
    case EffectCategory::Seasonal: return "Seasonal";
    case EffectCategory::Weather: return "Weather";
    case EffectCategory::Ambient: return "Ambient";
    case EffectCategory::LivingDesktop: return "Living Desktop";
    case EffectCategory::Festive: return "Festive";
    case EffectCategory::WindowMotion: return "Motion";
    case EffectCategory::Cursor: return "Cursor";
    }
    return "Seasonal";
}

bool isSafeManagedAssetId(std::string_view id) {
    if (id.empty() || id.size() > 64) return false;
    for (char c : id) {
        const bool ok = (c >= 'a' && c <= 'z') || (c >= 'A' && c <= 'Z') || (c >= '0' && c <= '9') || c == '-' || c == '_';
        if (!ok) return false;
    }
    return true;
}

void clampParams(EffectParams& p) {
    auto cl = [](double v, double lo, double hi, double def) {
        return std::isfinite(v) ? std::clamp(v, lo, hi) : def;
    };
    p.density = cl(p.density, 0.0, 1.0, 0.45);
    p.size = cl(p.size, 0.1, 2.0, 0.50);
    p.speed = cl(p.speed, 0.1, 2.0, 0.50);
    p.windStrength = cl(p.windStrength, 0.0, 1.0, 0.25);
    p.windDirection = cl(p.windDirection, -1.0, 1.0, 0.15);
    p.gravity = cl(p.gravity, 0.0, 2.0, 0.50);
    p.opacity = cl(p.opacity, 0.05, 1.0, 0.80);
    p.glow = cl(p.glow, 0.0, 1.0, 0.25);
    p.maxDepthDip = cl(p.maxDepthDip, 2.0, kHardMaxSnowDepthDip, 12.0);
    p.meltRate = cl(p.meltRate, 0.0, 1.0, 0.15);
    p.adhesion = cl(p.adhesion, 0.0, 1.0, 0.65);
    p.petalRatio = cl(p.petalRatio, 0.0, 1.0, 0.55);
    p.cursorRadiusDip = cl(p.cursorRadiusDip, 24.0, 320.0, 120.0);
    p.cursorStrength = cl(p.cursorStrength, -1.0, 1.0, 0.50);
    p.shootingRatio = cl(p.shootingRatio, 0.0, 1.0, 0.04);
    p.tintRgb &= 0x00FFFFFFu;
    if (!p.customTextureId.empty() && !isSafeManagedAssetId(p.customTextureId)) p.customTextureId.clear();
}

std::vector<EffectsPreset> builtInPresets() {
    auto single = [](const char* id, const char* name, EffectId eid) {
        EffectsPreset p;
        p.id = id;
        p.name = name;
        p.builtIn = true;
        p.layers.push_back({eid, true, descriptorOf(eid).defaults});
        return p;
    };
    std::vector<EffectsPreset> out;
    out.push_back(single("builtin-winter-snow", "Winter Snow — Subtle", EffectId::E01_WinterSnow));
    out.push_back(single("builtin-golden-mai", "Golden Mai (Hoa Mai Vang)", EffectId::E02_GoldenMai));
    out.push_back(single("builtin-peach-blossom", "Peach Blossom (Hoa Dao)", EffectId::E03_PeachBlossom));
    out.push_back(single("builtin-sakura", "Sakura — Cherry Blossom", EffectId::E04_Sakura));
    out.push_back(single("builtin-autumn-leaves", "Autumn Leaves", EffectId::E06_AutumnLeaves));
    out.push_back(single("builtin-rain", "Cozy Rain & Droplets", EffectId::E07_Rain));
    out.push_back(single("builtin-fireflies", "Evening Fireflies", EffectId::E13_Fireflies));
    out.push_back(single("builtin-stardust", "Midnight Stardust", EffectId::E14_Stardust));
    {
        EffectsPreset tet;
        tet.id = "builtin-vietnamese-tet";
        tet.name = "Vietnamese Tet (Mai & Dao)";
        tet.builtIn = true;
        tet.layers.push_back({EffectId::E26_VietnameseTet, true, descriptorOf(EffectId::E26_VietnameseTet).defaults});
        tet.layers.push_back({EffectId::E23_BloomingMai, true, descriptorOf(EffectId::E23_BloomingMai).defaults});
        out.push_back(std::move(tet));
    }
    out.push_back(single("builtin-mid-autumn", "Mid-Autumn (Den Ong Sao)", EffectId::E27_MidAutumn));
    out.push_back(single("builtin-christmas", "Christmas Snow & Frost", EffectId::E28_Christmas));
    return out;
}

std::vector<DynamicRule> defaultDynamicRules() {
    return {
        {"rule-tet", "Vietnamese Tet (Lunar New Year)", true, 90, RuleTrigger::FestivalTet, EffectId::E26_VietnameseTet, 300},
        {"rule-midautumn", "Mid-Autumn Festival", true, 85, RuleTrigger::FestivalMidAutumn, EffectId::E27_MidAutumn, 300},
        {"rule-christmas", "Christmas", true, 80, RuleTrigger::FestivalChristmas, EffectId::E28_Christmas, 300},
        {"rule-newyear", "New Year", true, 80, RuleTrigger::FestivalNewYear, EffectId::E29_NewYear, 600},
        {"rule-birthday", "Birthday Celebration", true, 95, RuleTrigger::UserBirthday, EffectId::E32_Birthday, 600},
        {"rule-weather-rain", "Live Weather: Rain", true, 70, RuleTrigger::WeatherRain, EffectId::E07_Rain, 300},
        {"rule-weather-snow", "Live Weather: Snow", true, 70, RuleTrigger::WeatherSnow, EffectId::E01_WinterSnow, 300},
        {"rule-december", "December Winter Snow", true, 60, RuleTrigger::SeasonDecember, EffectId::E01_WinterSnow, 300},
        {"rule-morning", "Morning Summer Breeze", true, 30, RuleTrigger::TimeMorning, EffectId::E05_SummerBreeze, 300},
        {"rule-evening", "Evening Fireflies", true, 30, RuleTrigger::TimeEvening, EffectId::E13_Fireflies, 300},
        {"rule-midnight", "Midnight Stardust", true, 30, RuleTrigger::TimeMidnight, EffectId::E14_Stardust, 300},
        {"rule-taskdone", "Explicit Task Completion", true, 100, RuleTrigger::ExplicitTaskDone, EffectId::E29_NewYear, 15},
    };
}

EffectsConfig defaultEffectsConfig() {
    EffectsConfig c;
    c.masterEnabled = false;
    c.activePresetId = "builtin-winter-snow";
    c.layers.push_back({EffectId::E01_WinterSnow, true, descriptorOf(EffectId::E01_WinterSnow).defaults});
    c.rules = defaultDynamicRules();
    return c;
}

std::vector<std::string> validatePreset(const EffectsPreset& preset) {
    std::vector<std::string> errs;
    if (preset.schemaVersion != 1 && preset.schemaVersion != kEffectsSchemaVersion) errs.push_back("unsupported preset schemaVersion");
    if (preset.id.empty() || preset.id.size() > kMaxStringLen) errs.push_back("preset.id invalid");
    if (preset.name.empty() || preset.name.size() > kMaxStringLen) errs.push_back("preset.name invalid");
    if (preset.layers.size() > kMaxPresetLayers) errs.push_back("preset.layers exceeds cap");
    if (!validFps(preset.fpsLimit)) errs.push_back("preset.fpsLimit must be 30, 60, 120, 144, 180, or 240");
    for (std::size_t i = 0; i < preset.layers.size(); ++i) {
        const auto& p = preset.layers[i].params;
        if (!isFiniteInRange(p.density, 0.0, 1.0) || !isFiniteInRange(p.opacity, 0.05, 1.0) ||
            !isFiniteInRange(p.size, 0.1, 2.0) || !isFiniteInRange(p.speed, 0.1, 2.0) ||
            !isFiniteInRange(p.maxDepthDip, 2.0, kHardMaxSnowDepthDip))
            errs.push_back("preset.layers[" + std::to_string(i) + "] has non-finite or out-of-range parameters");
        if (!p.customTextureId.empty() && !isSafeManagedAssetId(p.customTextureId))
            errs.push_back("preset.layers[" + std::to_string(i) + "].customTextureId unsafe");
    }
    return errs;
}

std::vector<std::string> validateConfig(const EffectsConfig& cfg) {
    std::vector<std::string> errs;
    if (cfg.schemaVersion != 1 && cfg.schemaVersion != kEffectsSchemaVersion) errs.push_back("unsupported schemaVersion");
    if (!validFps(cfg.fpsLimit)) errs.push_back("fpsLimit must be 30, 60, 120, 144, 180, or 240");
    if (cfg.layers.size() > kMaxPresetLayers) errs.push_back("layers exceeds cap");
    if (cfg.motionLayers.size() > kMaxPresetLayers) errs.push_back("motionLayers exceeds cap");
    if (cfg.cursorLayers.size() > kMaxPresetLayers) errs.push_back("cursorLayers exceeds cap");
    if (cfg.rules.size() > kMaxRules) errs.push_back("rules exceeds cap");
    if (cfg.userPresets.size() > kMaxUserPresets) errs.push_back("userPresets exceeds cap");
    if (cfg.excludedApps.size() > kMaxExcludedApps) errs.push_back("excludedApps exceeds cap");
    if (cfg.birthdayMonth < 0 || cfg.birthdayMonth > 12 || cfg.birthdayDay < 0 || cfg.birthdayDay > 31)
        errs.push_back("invalid birthday date");
    if (cfg.personalEvents.size() > kMaxPersonalEvents) errs.push_back("personalEvents exceeds cap");
    for (std::size_t i = 0; i < cfg.personalEvents.size(); ++i) {
        const auto& e = cfg.personalEvents[i];
        const std::string ep = "personalEvents[" + std::to_string(i) + "]";
        if (e.id.empty() || !isSafeManagedAssetId(e.id)) errs.push_back(ep + ".id invalid");
        if (!isValidMonthDay(e.month, e.day)) errs.push_back(ep + " date invalid");
        if (e.year != 0 && (e.year < 1900 || e.year > 2200)) errs.push_back(ep + ".year invalid");
        if (e.hour < 0 || e.hour > 23 || e.minute < 0 || e.minute > 59) errs.push_back(ep + " time invalid");
        if (e.label.size() > kMaxPersonalLabelBytes) errs.push_back(ep + ".label too long");
        if (e.themeId.size() > 64 || (!e.themeId.empty() && !isSafeManagedAssetId(e.themeId))) errs.push_back(ep + ".themeId invalid");
    }
    if (cfg.themeAuto.size() > kMaxThemeOverrides) errs.push_back("themeAuto exceeds cap");
    for (const auto& t : cfg.themeAuto)
        if (!isSafeManagedAssetId(t.themeId)) errs.push_back("themeAuto themeId invalid");
    if (cfg.manualThemeIds.size() > kMaxManualThemes) errs.push_back("manualThemeIds exceeds cap");
    for (const auto& id : cfg.manualThemeIds)
        if (!isSafeManagedAssetId(id)) errs.push_back("manualThemeIds entry invalid");
    if (cfg.bedtimeHour < -1 || cfg.bedtimeHour > 23) errs.push_back("bedtimeHour must be -1..23");
    if (!cfg.firstRunDate.empty() && !isIsoDate(cfg.firstRunDate)) errs.push_back("firstRunDate must be YYYY-MM-DD");
    if (cfg.weather.refreshMinutes < 15 || cfg.weather.refreshMinutes > 180)
        errs.push_back("weather.refreshMinutes must be in [15, 180]");
    if (!isFiniteInRange(cfg.weather.latitude, -90.0, 90.0) || !isFiniteInRange(cfg.weather.longitude, -180.0, 180.0))
        errs.push_back("weather coordinates invalid");
    for (const auto& pr : cfg.userPresets) {
        auto pe = validatePreset(pr);
        errs.insert(errs.end(), pe.begin(), pe.end());
    }
    return errs;
}

std::vector<std::string> parsePresetJson(std::string_view jsonText, EffectsPreset& out) {
    auto parsed = json::parse(jsonText, kMaxPresetJsonDepth, kMaxPresetJsonBytes);
    if (!parsed.value) return {"preset JSON parse error: " + parsed.error};
    EffectsPreset pr;
    std::vector<std::string> errs;
    parsePresetObj(*parsed.value, "preset", pr, errs);
    if (errs.empty()) errs = validatePreset(pr);
    if (errs.empty()) {
        for (auto& l : pr.layers) clampParams(l.params);
        out = std::move(pr);
    }
    return errs;
}

std::string serializePresetJson(const EffectsPreset& preset) {
    return json::stringify(presetToJsonValue(preset), 2);
}

std::vector<std::string> parseEffectsConfigJson(std::string_view jsonText, EffectsConfig& out) {
    auto parsed = json::parse(jsonText, kMaxPresetJsonDepth, kMaxPresetJsonBytes);
    if (!parsed.value) return {"effects config JSON parse error: " + parsed.error};
    if (parsed.value->type != json::Value::Type::Object) return {"effects config root must be an object"};

    EffectsConfig c = defaultEffectsConfig();
    std::vector<std::string> errs;
    const auto& root = *parsed.value;

    static constexpr const char* kRootKeys[] = {
        "schemaVersion", "masterEnabled", "fpsLimit", "quality", "monitorScope", "selectedMonitors",
        "excludedApps", "pauseOnFullscreen", "pauseOnBatterySaver", "respectReduceMotion", "quietMode",
        "allowPocEffects", "windowLayering", "activePresetId", "layers", "motionLayers", "cursorLayers",
        "automationEnabled", "manualOverride", "birthdayMonth", "birthdayDay", "rules", "weather", "userPresets",
        "manualThemeId", "manualThemeIds", "themeAuto", "personalEvents", "firstRunDate", "bedtimeHour", "morningGreeting"
    };
    for (const auto& [k, _] : root.object) {
        bool ok = false;
        for (const char* a : kRootKeys) ok = ok || k == a;
        if (!ok) errs.push_back("unknown key " + k);
    }

    auto readBool = [&](const char* key, bool& dst) {
        if (const auto* v = root.find(key)) {
            if (v->type != json::Value::Type::Bool) errs.push_back(std::string(key) + " must be boolean");
            else dst = v->boolean;
        }
    };
    auto readStrList = [&](const char* key, std::vector<std::string>& dst, std::size_t cap) {
        if (const auto* v = root.find(key)) {
            if (v->type != json::Value::Type::Array) { errs.push_back(std::string(key) + " must be array"); return; }
            if (v->array.size() > cap) { errs.push_back(std::string(key) + " exceeds cap"); return; }
            dst.clear();
            for (const auto& e : v->array) {
                if (e.type != json::Value::Type::String || e.string.empty() || e.string.size() > kMaxStringLen)
                    errs.push_back(std::string(key) + " item invalid");
                else dst.push_back(e.string);
            }
        }
    };

    int fileVersion = kEffectsSchemaVersion;
    if (const auto* sv = root.find("schemaVersion")) {
        if (sv->type != json::Value::Type::Number || (sv->number != 1.0 && sv->number != double(kEffectsSchemaVersion)))
            errs.push_back("schemaVersion must be 1 or 2");
        else fileVersion = int(sv->number);
    }
    readBool("masterEnabled", c.masterEnabled);
    if (const auto* fps = root.find("fpsLimit")) {
        if (fps->type != json::Value::Type::Number || !validFps(int(fps->number))) errs.push_back("fpsLimit must be 30, 60, 120, 144, 180, or 240");
        else c.fpsLimit = int(fps->number);
    }
    if (const auto* q = root.find("quality")) {
        if (q->type != json::Value::Type::String || !parseQuality(q->string, c.quality)) errs.push_back("quality invalid");
    }
    if (const auto* ms = root.find("monitorScope")) {
        if (ms->type != json::Value::Type::String || !parseScope(ms->string, c.monitorScope)) errs.push_back("monitorScope invalid");
    }
    readStrList("selectedMonitors", c.selectedMonitors, 16);
    readStrList("excludedApps", c.excludedApps, kMaxExcludedApps);
    readBool("pauseOnFullscreen", c.pauseOnFullscreen);
    readBool("pauseOnBatterySaver", c.pauseOnBatterySaver);
    readBool("respectReduceMotion", c.respectReduceMotion);
    readBool("quietMode", c.quietMode);
    readBool("allowPocEffects", c.allowPocEffects);
    if (const auto* wl = root.find("windowLayering")) {
        if (wl->type != json::Value::Type::String || !parseLayering(wl->string, c.windowLayering)) errs.push_back("windowLayering invalid");
    }
    if (const auto* ap = root.find("activePresetId")) {
        if (ap->type != json::Value::Type::String || ap->string.size() > kMaxStringLen) errs.push_back("activePresetId invalid");
        else c.activePresetId = ap->string;
    }
    if (const auto* ly = root.find("layers")) parseLayers(*ly, "layers", c.layers, errs);
    if (const auto* ml = root.find("motionLayers")) parseLayers(*ml, "motionLayers", c.motionLayers, errs);
    if (const auto* cl = root.find("cursorLayers")) parseLayers(*cl, "cursorLayers", c.cursorLayers, errs);
    readBool("automationEnabled", c.automationEnabled);
    readBool("manualOverride", c.manualOverride);
    if (const auto* bm = root.find("birthdayMonth")) {
        if (bm->type != json::Value::Type::Number) errs.push_back("birthdayMonth must be number");
        else c.birthdayMonth = int(bm->number);
    }
    if (const auto* bd = root.find("birthdayDay")) {
        if (bd->type != json::Value::Type::Number) errs.push_back("birthdayDay must be number");
        else c.birthdayDay = int(bd->number);
    }
    if (const auto* rl = root.find("rules")) {
        if (rl->type != json::Value::Type::Array || rl->array.size() > kMaxRules) errs.push_back("rules invalid or exceeds cap");
        else {
            c.rules.clear();
            for (std::size_t i = 0; i < rl->array.size(); ++i) {
                const auto& r = rl->array[i];
                const std::string rp = "rules[" + std::to_string(i) + "]";
                if (r.type != json::Value::Type::Object) { errs.push_back(rp + " must be object"); continue; }
                DynamicRule dr;
                if (const auto* v = r.find("id"); v && v->type == json::Value::Type::String && !v->string.empty()) dr.id = v->string;
                else errs.push_back(rp + ".id required");
                if (const auto* v = r.find("name"); v && v->type == json::Value::Type::String) dr.name = v->string;
                if (const auto* v = r.find("enabled"); v && v->type == json::Value::Type::Bool) dr.enabled = v->boolean;
                if (const auto* v = r.find("priority"); v && v->type == json::Value::Type::Number) dr.priority = std::clamp(int(v->number), 0, 1000);
                if (const auto* v = r.find("trigger"); v && v->type == json::Value::Type::String) {
                    if (!parseTrigger(v->string, dr.trigger)) errs.push_back(rp + ".trigger invalid");
                } else errs.push_back(rp + ".trigger required");
                if (const auto* v = r.find("actionEffect"); v && v->type == json::Value::Type::String) {
                    if (auto eid = parseEffectId(v->string)) dr.actionEffect = *eid;
                    else errs.push_back(rp + ".actionEffect unknown");
                } else errs.push_back(rp + ".actionEffect required");
                if (const auto* v = r.find("cooldownSeconds"); v && v->type == json::Value::Type::Number)
                    dr.cooldownSeconds = std::clamp(int(v->number), 0, 86400);
                c.rules.push_back(std::move(dr));
            }
        }
    }
    if (const auto* wt = root.find("weather")) {
        if (wt->type != json::Value::Type::Object) errs.push_back("weather must be object");
        else {
            if (const auto* v = wt->find("enabled"); v && v->type == json::Value::Type::Bool) c.weather.enabled = v->boolean;
            if (const auto* v = wt->find("city"); v && v->type == json::Value::Type::String && v->string.size() <= kMaxStringLen) c.weather.city = v->string;
            if (const auto* v = wt->find("latitude"); v && v->type == json::Value::Type::Number) c.weather.latitude = v->number;
            if (const auto* v = wt->find("longitude"); v && v->type == json::Value::Type::Number) c.weather.longitude = v->number;
            if (const auto* v = wt->find("refreshMinutes"); v && v->type == json::Value::Type::Number) c.weather.refreshMinutes = int(v->number);
        }
    }
    if (const auto* up = root.find("userPresets")) {
        if (up->type != json::Value::Type::Array || up->array.size() > kMaxUserPresets) errs.push_back("userPresets invalid");
        else {
            c.userPresets.clear();
            for (std::size_t i = 0; i < up->array.size(); ++i) {
                EffectsPreset pr;
                parsePresetObj(up->array[i], "userPresets[" + std::to_string(i) + "]", pr, errs);
                pr.builtIn = false;
                c.userPresets.push_back(std::move(pr));
            }
        }
    }

    readBool("morningGreeting", c.morningGreeting);
    if (const auto* v = root.find("manualThemeIds")) {
        if (v->type != json::Value::Type::Array) errs.push_back("manualThemeIds must be array");
        else if (v->array.size() > kMaxManualThemes) errs.push_back("manualThemeIds exceeds cap");
        else
            for (const auto& e : v->array) {
                if (e.type != json::Value::Type::String) { errs.push_back("manualThemeIds entry must be string"); break; }
                if (std::find(c.manualThemeIds.begin(), c.manualThemeIds.end(), e.string) == c.manualThemeIds.end())
                    c.manualThemeIds.push_back(e.string);
            }
    }
    // Files written before several themes could stack hold one id.
    if (const auto* v = root.find("manualThemeId")) {
        if (v->type != json::Value::Type::String) errs.push_back("manualThemeId must be string");
        else if (!v->string.empty() && c.manualThemeIds.empty()) c.manualThemeIds.push_back(v->string);
    }
    if (const auto* v = root.find("firstRunDate")) {
        if (v->type != json::Value::Type::String) errs.push_back("firstRunDate must be string");
        else c.firstRunDate = v->string;
    }
    if (const auto* v = root.find("bedtimeHour")) {
        if (v->type != json::Value::Type::Number || v->number != double(int(v->number))) errs.push_back("bedtimeHour must be integer");
        else c.bedtimeHour = int(v->number);
    }
    if (const auto* ta = root.find("themeAuto")) {
        if (ta->type != json::Value::Type::Array || ta->array.size() > kMaxThemeOverrides) errs.push_back("themeAuto invalid or exceeds cap");
        else {
            c.themeAuto.clear();
            for (const auto& e : ta->array) {
                const auto* id = e.type == json::Value::Type::Object ? e.find("themeId") : nullptr;
                const auto* on = e.type == json::Value::Type::Object ? e.find("auto") : nullptr;
                if (!id || id->type != json::Value::Type::String || !on || on->type != json::Value::Type::Bool || e.object.size() != 2) {
                    errs.push_back("themeAuto item invalid");
                    continue;
                }
                c.themeAuto.push_back({id->string, on->boolean});
            }
        }
    }
    if (const auto* pe = root.find("personalEvents")) {
        if (pe->type != json::Value::Type::Array || pe->array.size() > kMaxPersonalEvents) errs.push_back("personalEvents invalid or exceeds cap");
        else {
            c.personalEvents.clear();
            for (std::size_t i = 0; i < pe->array.size(); ++i) {
                const auto& e = pe->array[i];
                const std::string ep = "personalEvents[" + std::to_string(i) + "]";
                if (e.type != json::Value::Type::Object) { errs.push_back(ep + " must be object"); continue; }
                PersonalEvent ev;
                for (const auto& [k, v] : e.object) {
                    auto integer = [&](int& dst) {
                        if (v.type != json::Value::Type::Number || !std::isfinite(v.number) || v.number != double(int(v.number)))
                            errs.push_back(ep + "." + k + " must be integer");
                        else dst = int(v.number);
                    };
                    auto str = [&](std::string& dst) {
                        if (v.type != json::Value::Type::String) errs.push_back(ep + "." + k + " must be string");
                        else dst = v.string;
                    };
                    if (k == "id") str(ev.id);
                    else if (k == "kind") {
                        if (v.type != json::Value::Type::String || !parsePersonalKind(v.string, ev.kind)) errs.push_back(ep + ".kind invalid");
                    }
                    else if (k == "month") integer(ev.month);
                    else if (k == "day") integer(ev.day);
                    else if (k == "year") integer(ev.year);
                    else if (k == "hour") integer(ev.hour);
                    else if (k == "minute") integer(ev.minute);
                    else if (k == "themeId") str(ev.themeId);
                    else if (k == "label") { str(ev.label); ev.label = clampUtf8(ev.label, kMaxPersonalLabelBytes); }
                    else if (k == "enabled") {
                        if (v.type != json::Value::Type::Bool) errs.push_back(ep + ".enabled must be boolean");
                        else ev.enabled = v.boolean;
                    }
                    else errs.push_back("unknown key " + ep + "." + k);
                }
                c.personalEvents.push_back(std::move(ev));
            }
        }
    }
    // Version 1 kept one birthday as two numbers; version 2 keeps it as a personal event too.
    if (fileVersion == 1 && c.birthdayMonth > 0 && isValidMonthDay(c.birthdayMonth, c.birthdayDay) && c.personalEvents.empty()) {
        PersonalEvent b;
        b.id = "birthday";
        b.kind = PersonalEventKind::Birthday;
        b.month = c.birthdayMonth;
        b.day = c.birthdayDay;
        c.personalEvents.push_back(std::move(b));
    }
    c.schemaVersion = kEffectsSchemaVersion;

    if (errs.empty()) errs = validateConfig(c);
    if (errs.empty()) {
        for (auto& l : c.layers) clampParams(l.params);
        for (auto& l : c.motionLayers) clampParams(l.params);
        for (auto& l : c.cursorLayers) clampParams(l.params);
        out = std::move(c);
    }
    return errs;
}

std::string serializeEffectsConfigJson(const EffectsConfig& cfg) {
    auto o = jObj();
    put(o, "schemaVersion", jNum(double(cfg.schemaVersion)));
    put(o, "masterEnabled", jBool(cfg.masterEnabled));
    put(o, "fpsLimit", jNum(double(cfg.fpsLimit)));
    put(o, "quality", jStr(qualityToStr(cfg.quality)));
    put(o, "monitorScope", jStr(scopeToStr(cfg.monitorScope)));
    auto sm = jArr();
    for (const auto& s : cfg.selectedMonitors) sm.array.push_back(jStr(s));
    put(o, "selectedMonitors", std::move(sm));
    auto ex = jArr();
    for (const auto& s : cfg.excludedApps) ex.array.push_back(jStr(s));
    put(o, "excludedApps", std::move(ex));
    put(o, "pauseOnFullscreen", jBool(cfg.pauseOnFullscreen));
    put(o, "pauseOnBatterySaver", jBool(cfg.pauseOnBatterySaver));
    put(o, "respectReduceMotion", jBool(cfg.respectReduceMotion));
    put(o, "quietMode", jBool(cfg.quietMode));
    put(o, "allowPocEffects", jBool(cfg.allowPocEffects));
    put(o, "windowLayering", jStr(layeringToStr(cfg.windowLayering)));
    put(o, "activePresetId", jStr(cfg.activePresetId));
    auto ly = jArr();
    for (const auto& l : cfg.layers) ly.array.push_back(layerToJson(l));
    put(o, "layers", std::move(ly));
    auto ml = jArr();
    for (const auto& l : cfg.motionLayers) ml.array.push_back(layerToJson(l));
    put(o, "motionLayers", std::move(ml));
    auto cl = jArr();
    for (const auto& l : cfg.cursorLayers) cl.array.push_back(layerToJson(l));
    put(o, "cursorLayers", std::move(cl));
    put(o, "automationEnabled", jBool(cfg.automationEnabled));
    put(o, "manualOverride", jBool(cfg.manualOverride));
    put(o, "birthdayMonth", jNum(double(cfg.birthdayMonth)));
    put(o, "birthdayDay", jNum(double(cfg.birthdayDay)));
    auto rl = jArr();
    for (const auto& r : cfg.rules) {
        auto ro = jObj();
        put(ro, "id", jStr(r.id));
        put(ro, "name", jStr(r.name));
        put(ro, "enabled", jBool(r.enabled));
        put(ro, "priority", jNum(double(r.priority)));
        put(ro, "trigger", jStr(triggerToStr(r.trigger)));
        put(ro, "actionEffect", jStr(effectCode(r.actionEffect)));
        put(ro, "cooldownSeconds", jNum(double(r.cooldownSeconds)));
        rl.array.push_back(std::move(ro));
    }
    put(o, "rules", std::move(rl));
    auto wt = jObj();
    put(wt, "enabled", jBool(cfg.weather.enabled));
    put(wt, "city", jStr(cfg.weather.city));
    put(wt, "latitude", jNum(cfg.weather.latitude));
    put(wt, "longitude", jNum(cfg.weather.longitude));
    put(wt, "refreshMinutes", jNum(double(cfg.weather.refreshMinutes)));
    put(o, "weather", std::move(wt));
    auto up = jArr();
    for (const auto& pr : cfg.userPresets) up.array.push_back(presetToJsonValue(pr));
    put(o, "userPresets", std::move(up));
    auto mt = jArr();
    for (const auto& id : cfg.manualThemeIds) mt.array.push_back(jStr(id));
    put(o, "manualThemeIds", std::move(mt));
    auto ta = jArr();
    for (const auto& t : cfg.themeAuto) {
        auto to = jObj();
        put(to, "themeId", jStr(t.themeId));
        put(to, "auto", jBool(t.autoOn));
        ta.array.push_back(std::move(to));
    }
    put(o, "themeAuto", std::move(ta));
    auto pe = jArr();
    for (const auto& e : cfg.personalEvents) {
        auto eo = jObj();
        put(eo, "id", jStr(e.id));
        put(eo, "kind", jStr(personalKindToStr(e.kind)));
        put(eo, "month", jNum(double(e.month)));
        put(eo, "day", jNum(double(e.day)));
        put(eo, "year", jNum(double(e.year)));
        put(eo, "hour", jNum(double(e.hour)));
        put(eo, "minute", jNum(double(e.minute)));
        put(eo, "themeId", jStr(e.themeId));
        put(eo, "label", jStr(e.label));
        put(eo, "enabled", jBool(e.enabled));
        pe.array.push_back(std::move(eo));
    }
    put(o, "personalEvents", std::move(pe));
    put(o, "firstRunDate", jStr(cfg.firstRunDate));
    put(o, "bedtimeHour", jNum(double(cfg.bedtimeHour)));
    put(o, "morningGreeting", jBool(cfg.morningGreeting));
    return json::stringify(o, 2);
}

}  // namespace mc::effects
