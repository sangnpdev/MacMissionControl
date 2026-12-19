#include "effects/effects_themes.h"

#include <algorithm>
#include <iterator>

namespace mc::effects {

namespace {

using E = EffectId;
using SK = SpriteKind;

EffectLayerConfig L(EffectId id, int style = 0) {
    EffectLayerConfig l;
    l.effectId = id;
    l.enabled = true;
    l.params = descriptorOf(id).defaults;
    l.params.style = std::uint8_t(style);
    return l;
}

template <class F>
EffectLayerConfig L(EffectId id, int style, F tweak) {
    auto l = L(id, style);
    tweak(l.params);
    return l;
}

DateRule Fx(int m, int d, int before = 0, int after = 0) { return {DateRuleKind::Fixed, m, d, 0, 1, before, after}; }
DateRule Lu(int m, int d, int before = 0, int after = 0) { return {DateRuleKind::Lunar, m, d, 0, 1, before, after}; }
DateRule Nth(int m, int weekday, int nth) { return {DateRuleKind::NthWeekday, m, 1, weekday, nth, 0, 0}; }
DateRule EasterRule(int before, int after) { return {DateRuleKind::Easter, 1, 1, 0, 1, before, after}; }

// Diwali (Lakshmi Puja day), from Drik Panchang's published festival calendar:
// https://www.drikpanchang.com/hindu-festivals/diwali/diwali.html . Outside these years the theme is by hand only.
constexpr SolarDate kDiwali[] = {{2026, 11, 8}, {2027, 10, 29}, {2028, 10, 17}, {2029, 11, 5}, {2030, 10, 26}};

int S(DriftStyle s) { return int(s); }
int S(FlyerStyle s) { return int(s); }
int S(DecorStyle s) { return int(s); }
int S(WalkerStyle s) { return int(s); }
int S(BackdropStyle s) { return int(s); }
int S(AtmosphereStyle s) { return int(s); }
int S(BannerStyle s) { return int(s); }
int S(FireworkStyle s) { return int(s); }
int S(SkyLanternStyle s) { return int(s); }
int S(WaterLanternStyle s) { return int(s); }
int S(DigitalRainStyle s) { return int(s); }

std::vector<ThemeDescriptor> buildCatalog() {
    using G = ThemeGroup;
    std::vector<ThemeDescriptor> t;
    auto add = [&](ThemeDescriptor d) { t.push_back(std::move(d)); };
    auto petalsOnly = [](EffectParams& p) { p.petalRatio = 1.0; };

    // 1. Vietnamese holidays: on by themselves unless the user turns a theme off.
    add({"vn-tet", "Lunar New Year (Tet)", "T\xE1\xBA\xBFt Nguy\xC3\xAAn \xC4\x90\xC3\xA1n", "\xF0\x9F\xA7\xA7", G::VietnamHoliday,
         {Lu(1, 1, 2, 5)}, 0, 24, true, 90,
         {L(E::E02_GoldenMai), L(E::E03_PeachBlossom), L(E::E26_VietnameseTet), L(E::E49_ThemedDrift, S(DriftStyle::LuckyEnvelope), [](EffectParams& p) { p.density = 0.18; })},
         {SK::BanhChung, SK::Kumquat, SK::Firecracker, SK::LuckyEnvelope, SK::TetLantern, SK::GoldenMaiWhole, SK::PeachBlossomWhole, SK::GoldCoin},
         "Ch\xC3\xBA" "c M\xE1\xBB\xAB" "ng N\xC4\x83m M\xE1\xBB\x9Bi"});
    add({"vn-tet-eve", "New Year's Eve (Giao thua)", "\xC4\x90\xC3\xAAm Giao th\xE1\xBB\xAB" "a", "\xF0\x9F\x8E\x86", G::VietnamHoliday,
         {Lu(1, 1, 1, 0)}, 23, 1, true, 92,
         {L(E::E02_GoldenMai), L(E::E03_PeachBlossom), L(E::E26_VietnameseTet), L(E::E46_Fireworks, S(FireworkStyle::Peony))},
         {SK::BanhChung, SK::Kumquat, SK::Firecracker, SK::LuckyEnvelope, SK::TetLantern},
         "Ch\xC3\xBA" "c M\xE1\xBB\xAB" "ng N\xC4\x83m M\xE1\xBB\x9Bi"});
    add({"vn-mid-autumn", "Mid-Autumn Festival", "T\xE1\xBA\xBFt Trung Thu", "\xF0\x9F\xA5\xAE", G::VietnamHoliday,
         {Lu(8, 15, 2, 1)}, 0, 24, true, 90,
         {L(E::E27_MidAutumn), L(E::E47_SkyLanterns, S(SkyLanternStyle::Star), [](EffectParams& p) { p.density = 0.3; }),
          L(E::E53_SkyBackdrop, S(BackdropStyle::FullMoon))},
         {SK::Mooncake, SK::StarLantern, SK::TetLantern, SK::Moon, SK::Rabbit}});
    add({"vn-new-year", "New Year", "T\xE1\xBA\xBFt D\xC6\xB0\xC6\xA1ng l\xE1\xBB\x8B" "ch", "\xF0\x9F\x8E\x87", G::VietnamHoliday,
         {Fx(1, 1, 1, 0)}, 18, 24, true, 88,
         {L(E::E55_TextBanner, S(BannerStyle::Countdown)), L(E::E46_Fireworks, S(FireworkStyle::Classic)), L(E::E29_NewYear)},
         {SK::PartyHat, SK::BalloonSprite, SK::GoldStar, SK::Firecracker},
         "Ch\xC3\xBA" "c M\xE1\xBB\xAB" "ng N\xC4\x83m M\xE1\xBB\x9Bi"});
    add({"vn-doan-ngo", "Doan Ngo Festival", "T\xE1\xBA\xBFt \xC4\x90oan Ng\xE1\xBB\x8D", "\xF0\x9F\x90\x89", G::VietnamHoliday,
         {Lu(5, 5)}, 0, 24, true, 90,
         {L(E::E52_Walkers, S(WalkerStyle::DragonBoat)), L(E::E54_ScreenAtmosphere, S(AtmosphereStyle::OceanShimmer)),
          L(E::E49_ThemedDrift, S(DriftStyle::BambooLeaf), [](EffectParams& p) { p.density = 0.25; })},
         {SK::DragonBoat, SK::BambooLeaf, SK::LotusPetal}});
    add({"vn-nguyen-tieu", "Lantern Full Moon (Nguyen Tieu)", "T\xE1\xBA\xBFt Nguy\xC3\xAAn Ti\xC3\xAAu", "\xF0\x9F\x8F\xAE", G::VietnamHoliday,
         {Lu(1, 15)}, 0, 24, true, 90,
         {L(E::E48_WaterLanterns, S(WaterLanternStyle::Candle)), L(E::E53_SkyBackdrop, S(BackdropStyle::FullMoon))},
         {SK::WaterLantern, SK::TetLantern, SK::Moon}});
    add({"vn-vu-lan", "Vu Lan", "L\xE1\xBB\x85 Vu Lan", "\xF0\x9F\x8C\xB8", G::VietnamHoliday,
         {Lu(7, 15)}, 0, 24, true, 90,
         {L(E::E49_ThemedDrift, S(DriftStyle::LotusPetal), [](EffectParams& p) { p.density = 0.3; }),
          L(E::E48_WaterLanterns, S(WaterLanternStyle::Lotus)), L(E::E31_ValentinesDay, 0, petalsOnly)},
         {SK::WaterLantern, SK::LotusPetal, SK::Rose, SK::Candle}});
    add({"vn-national-day", "National Day 2/9", "Qu\xE1\xBB\x91" "c kh\xC3\xA1nh 2/9", "\xF0\x9F\x87\xBB\xF0\x9F\x87\xB3", G::VietnamHoliday,
         {Fx(9, 2)}, 0, 24, true, 90,
         {L(E::E51_LedgeDecor, S(DecorStyle::VietnamFlag)), L(E::E46_Fireworks, S(FireworkStyle::Gold), [](EffectParams& p) { p.density = 0.3; }),
          L(E::E49_ThemedDrift, S(DriftStyle::GoldStar), [](EffectParams& p) { p.density = 0.2; })},
         {SK::VietnamFlag, SK::GoldStar, SK::Dove}});
    add({"vn-reunification", "Reunification Day 30/4", "Ng\xC3\xA0y Th\xE1\xBB\x91ng nh\xE1\xBA\xA5t 30/4", "\xF0\x9F\x95\x8A", G::VietnamHoliday,
         {Fx(4, 30)}, 0, 24, true, 90,
         {L(E::E50_Flyers, S(FlyerStyle::Dove)), L(E::E51_LedgeDecor, S(DecorStyle::VietnamFlag))},
         {SK::VietnamFlag, SK::Dove, SK::GoldStar}});
    add({"vn-hung-kings", "Hung Kings Commemoration", "Gi\xE1\xBB\x97 T\xE1\xBB\x95 H\xC3\xB9ng V\xC6\xB0\xC6\xA1ng", "\xF0\x9F\xA5\x81", G::VietnamHoliday,
         {Lu(3, 10)}, 0, 24, true, 90,
         {L(E::E53_SkyBackdrop, S(BackdropStyle::BronzeDrum)), L(E::E50_Flyers, S(FlyerStyle::LacBird)),
          L(E::E53_SkyBackdrop, S(BackdropStyle::AncientClouds))},
         {SK::BronzeDrum, SK::LacBird, SK::BanhChung, SK::AncientCloud}});
    add({"vn-women-2010", "Vietnamese Women's Day", "Ng\xC3\xA0y Ph\xE1\xBB\xA5 n\xE1\xBB\xAF Vi\xE1\xBB\x87t Nam", "\xF0\x9F\x8C\xB9", G::VietnamHoliday,
         {Fx(10, 20)}, 0, 24, true, 90,
         {L(E::E31_ValentinesDay, 0, petalsOnly), L(E::E49_ThemedDrift, S(DriftStyle::TulipPetal), [](EffectParams& p) { p.density = 0.2; })},
         {SK::Rose, SK::GiftBox, SK::TulipPetal}});
    add({"vn-teachers", "Teachers' Day", "Ng\xC3\xA0y Nh\xC3\xA0 gi\xC3\xA1o Vi\xE1\xBB\x87t Nam", "\xF0\x9F\x93\x9C", G::VietnamHoliday,
         {Fx(11, 20)}, 0, 24, true, 90,
         {L(E::E49_ThemedDrift, S(DriftStyle::PaperLetter), [](EffectParams& p) { p.density = 0.2; }), L(E::E50_Flyers, S(FlyerStyle::PaperPlane)),
          L(E::E49_ThemedDrift, S(DriftStyle::TulipPetal), [](EffectParams& p) { p.density = 0.2; })},
         {SK::PaperLetter, SK::PaperPlane, SK::Rose, SK::GiftBox}});
    add({"vn-kitchen-gods", "Kitchen Gods Day", "\xC3\x94ng C\xC3\xB4ng \xC3\x94ng T\xC3\xA1o", "\xF0\x9F\x90\x9F", G::VietnamHoliday,
         {Lu(12, 23)}, 0, 24, true, 90,
         {L(E::E50_Flyers, S(FlyerStyle::GoldenCarp)), L(E::E53_SkyBackdrop, S(BackdropStyle::AncientClouds)), L(E::E17_Bubbles)},
         {SK::GoldenCarp, SK::AncientCloud, SK::Kumquat}});

    // 2. International.
    add({"int-christmas", "Christmas", "Gi\xC3\xA1ng sinh", "\xF0\x9F\x8E\x84", G::International,
         {Fx(12, 25, 1, 1)}, 0, 24, true, 80,
         {L(E::E28_Christmas), L(E::E01_WinterSnow), L(E::E08_Frost), L(E::E50_Flyers, S(FlyerStyle::ReindeerSleigh))},
         {SK::Snowman, SK::GiftBox, SK::SantaClaus, SK::ChristmasTree, SK::CandyCane, SK::Bell, SK::Ornament, SK::Stocking, SK::ReindeerSleigh},
         "Merry Christmas"});
    add({"int-halloween", "Halloween", "Halloween", "\xF0\x9F\x8E\x83", G::International,
         {Fx(10, 31, 2, 0)}, 0, 24, true, 80,
         {L(E::E30_Halloween), L(E::E50_Flyers, S(FlyerStyle::Bat)), L(E::E50_Flyers, S(FlyerStyle::Ghost)),
          L(E::E54_ScreenAtmosphere, S(AtmosphereStyle::TintMist), [](EffectParams& p) { p.tintRgb = 0x7C3AED; })},
         {SK::Pumpkin, SK::Bat, SK::Ghost, SK::Candle, SK::Candy}});
    add({"int-valentine", "Valentine's Day", "L\xE1\xBB\x85 T\xC3\xACnh nh\xC3\xA2n", "\xF0\x9F\x92\x9D", G::International,
         {Fx(2, 14)}, 0, 24, true, 80,
         {L(E::E31_ValentinesDay), L(E::E49_ThemedDrift, S(DriftStyle::PaperLetter), [](EffectParams& p) { p.density = 0.15; })},
         {SK::Rose, SK::Heart, SK::GiftBox, SK::PaperLetter, SK::CrystalHeart}});
    add({"int-white-valentine", "White Day", "Valentine Tr\xE1\xBA\xAFng", "\xF0\x9F\x8D\xAB", G::International,
         {Fx(3, 14)}, 0, 24, false, 80,
         {L(E::E49_ThemedDrift, S(DriftStyle::WhiteChocolate), [](EffectParams& p) { p.density = 0.25; }),
          L(E::E49_ThemedDrift, S(DriftStyle::CrystalHeart), [](EffectParams& p) { p.density = 0.2; })},
         {SK::WhiteChocolate, SK::CrystalHeart, SK::GiftBox, SK::Rose}});
    add({"int-easter", "Easter", "L\xE1\xBB\x85 Ph\xE1\xBB\xA5" "c sinh", "\xF0\x9F\xA5\x9A", G::International,
         {EasterRule(2, 1)}, 0, 24, false, 80,
         {L(E::E51_LedgeDecor, S(DecorStyle::EasterEgg)), L(E::E52_Walkers, S(WalkerStyle::Rabbit))},
         {SK::EasterEgg, SK::Rabbit, SK::Sprout, SK::TulipPetal}});
    add({"int-st-patrick", "St. Patrick's Day", "L\xE1\xBB\x85 Th\xC3\xA1nh Patrick", "\xE2\x98\x98", G::International,
         {Fx(3, 17)}, 0, 24, false, 80,
         {L(E::E49_ThemedDrift, S(DriftStyle::Clover), [](EffectParams& p) { p.density = 0.3; }),
          L(E::E49_ThemedDrift, S(DriftStyle::GoldCoin), [](EffectParams& p) { p.density = 0.12; })},
         {SK::Clover, SK::GoldCoin}});
    add({"int-thanksgiving", "Thanksgiving", "L\xE1\xBB\x85 T\xE1\xBA\xA1 \xC6\xA1n", "\xF0\x9F\xA6\x83", G::International,
         {Nth(11, 4, 4)}, 0, 24, false, 80,
         {L(E::E06_AutumnLeaves), L(E::E51_LedgeDecor, S(DecorStyle::Pumpkin))},
         {SK::Pumpkin, SK::AutumnLeaf, SK::Candle}});
    add({"int-earth-day", "Earth Day", "Ng\xC3\xA0y Tr\xC3\xA1i \xC4\x90\xE1\xBA\xA5t", "\xF0\x9F\x8C\x8D", G::International,
         {Fx(4, 22)}, 0, 24, false, 80,
         {L(E::E51_LedgeDecor, S(DecorStyle::Sprout)), L(E::E24_Butterflies), L(E::E22_LivingNature)},
         {SK::Sprout, SK::Butterfly, SK::Clover}});
    add({"int-womens-day", "International Women's Day", "Qu\xE1\xBB\x91" "c t\xE1\xBA\xBF Ph\xE1\xBB\xA5 n\xE1\xBB\xAF 8/3", "\xF0\x9F\x8C\xB7", G::International,
         {Fx(3, 8)}, 0, 24, true, 80,
         {L(E::E49_ThemedDrift, S(DriftStyle::TulipPetal), [](EffectParams& p) { p.density = 0.35; })},
         {SK::TulipPetal, SK::Rose, SK::GiftBox}});
    add({"int-childrens-day", "Children's Day", "Qu\xE1\xBB\x91" "c t\xE1\xBA\xBF Thi\xE1\xBA\xBFu nhi", "\xF0\x9F\x8E\x88", G::International,
         {Fx(6, 1)}, 0, 24, true, 80,
         {L(E::E32_Birthday), L(E::E49_ThemedDrift, S(DriftStyle::Candy), [](EffectParams& p) { p.density = 0.2; }), L(E::E50_Flyers, S(FlyerStyle::PaperPlane))},
         {SK::BalloonSprite, SK::Candy, SK::PaperPlane, SK::PartyHat}});
    add({"int-pride", "Pride Month", "Th\xC3\xA1ng T\xE1\xBB\xB1 h\xC3\xA0o", "\xF0\x9F\x8C\x88", G::International,
         {Fx(6, 1, 0, 29)}, 0, 24, false, 70,
         {L(E::E54_ScreenAtmosphere, S(AtmosphereStyle::PrideRibbon))},
         {SK::Heart, SK::BalloonSprite}});
    add({"int-diwali", "Diwali", "L\xE1\xBB\x85 h\xE1\xBB\x99i \xC3\xA1nh s\xC3\xA1ng Diwali", "\xF0\x9F\xAA\x94", G::International,
         {DateRule{DateRuleKind::Table, 1, 1, 0, 1, 2, 2, kDiwali, std::size(kDiwali)}}, 0, 24, false, 80,
         {L(E::E51_LedgeDecor, S(DecorStyle::DiyaLamp)), L(E::E16_Embers), L(E::E46_Fireworks, S(FireworkStyle::Gold), [](EffectParams& p) { p.density = 0.25; })},
         {SK::DiyaLamp, SK::MarigoldGarland, SK::Candle}});
    add({"int-tanabata", "Tanabata", "Th\xE1\xBA\xA5t T\xE1\xBB\x8B" "ch", "\xF0\x9F\x8E\x8B", G::International,
         {Fx(7, 7)}, 0, 24, false, 80,
         {L(E::E51_LedgeDecor, S(DecorStyle::WishStrips)), L(E::E14_Stardust, 0, [](EffectParams& p) { p.shootingRatio = 0.3; })},
         {SK::WishStrip, SK::GoldStar, SK::BambooLeaf}});
    add({"int-hanami", "Hanami", "Ng\xE1\xBA\xAFm hoa anh \xC4\x91\xC3\xA0o", "\xF0\x9F\x8C\xB8", G::International,
         {Fx(3, 25, 0, 21)}, 0, 24, false, 60,
         {L(E::E04_Sakura, 0, [](EffectParams& p) { p.accumulation = true; })},
         {SK::SakuraPetal, SK::Butterfly}});
    add({"int-dia-muertos", "Day of the Dead", "Ng\xC3\xA0y c\xE1\xBB\xA7" "a ng\xC6\xB0\xE1\xBB\x9Di \xC4\x91\xC3\xA3 khu\xE1\xBA\xA5t", "\xF0\x9F\x92\x80", G::International,
         {Fx(11, 1, 0, 1)}, 0, 24, false, 80,
         {L(E::E49_ThemedDrift, S(DriftStyle::MarigoldPetal), [](EffectParams& p) { p.density = 0.3; }),
          L(E::E51_LedgeDecor, S(DecorStyle::Candle)), L(E::E51_LedgeDecor, S(DecorStyle::MarigoldGarland))},
         {SK::MarigoldGarland, SK::Candle, SK::MarigoldPetal}});
    add({"int-april-fools", "April Fools' Day", "C\xC3\xA1 th\xC3\xA1ng T\xC6\xB0", "\xF0\x9F\x83\x8F", G::International,
         {Fx(4, 1)}, 0, 24, false, 80,
         {L(E::E52_Walkers, S(WalkerStyle::PixelCritter)), L(E::E49_ThemedDrift, S(DriftStyle::Candy), [](EffectParams& p) { p.density = 0.2; })},
         {SK::PixelCritter, SK::Candy, SK::PartyHat}});

    // 3. Seasons and weather: by hand.
    add({"season-spring", "Spring Awakening", "M\xC3\xB9" "a xu\xC3\xA2n", "\xF0\x9F\x8C\xB1", G::SeasonWeather, {}, 0, 24, false, 40,
         {L(E::E24_Butterflies), L(E::E51_LedgeDecor, S(DecorStyle::Sprout)), L(E::E04_Sakura, 0, [](EffectParams& p) { p.density = 0.18; })},
         {SK::Sprout, SK::Butterfly, SK::SakuraPetal, SK::TulipPetal}});
    add({"season-summer", "Summer Breeze", "M\xC3\xB9" "a h\xC3\xA8", "\xE2\x98\x80", G::SeasonWeather, {}, 0, 24, false, 40,
         {L(E::E05_SummerBreeze)}, {SK::Butterfly, SK::DustMote}});
    add({"season-autumn", "Autumn Memories", "M\xC3\xB9" "a thu", "\xF0\x9F\x8D\x82", G::SeasonWeather, {}, 0, 24, false, 40,
         {L(E::E06_AutumnLeaves)}, {SK::AutumnLeaf, SK::Pumpkin, SK::Mooncake}});
    add({"season-winter", "Winter Wonderland", "M\xC3\xB9" "a \xC4\x91\xC3\xB4ng", "\xE2\x9D\x84", G::SeasonWeather, {}, 0, 24, false, 40,
         {L(E::E01_WinterSnow), L(E::E08_Frost)}, {SK::Snowman, SK::Penguin, SK::Snowflake}});
    add({"weather-rain", "Rainy Day", "Ng\xC3\xA0y m\xC6\xB0" "a", "\xF0\x9F\x8C\xA7", G::SeasonWeather, {}, 0, 24, false, 40,
         {L(E::E07_Rain)}, {SK::WaterDroplet, SK::PaperPlane}});
    add({"weather-storm", "Thunderstorm", "Gi\xC3\xB4ng b\xC3\xA3o", "\xE2\x9B\x88", G::SeasonWeather, {}, 0, 24, false, 40,
         {L(E::E10_Thunderstorm, 0, [](EffectParams& p) { p.flashOptIn = false; })}, {SK::WaterDroplet}});
    add({"weather-fog", "Foggy Morning", "S\xC6\xB0\xC6\xA1ng s\xE1\xBB\x9Bm", "\xF0\x9F\x8C\xAB", G::SeasonWeather, {}, 0, 24, false, 40,
         {L(E::E09_Fog)}, {SK::AncientCloud}});
    add({"weather-golden-hour", "Golden Hour", "Gi\xE1\xBB\x9D v\xC3\xA0ng", "\xF0\x9F\x8C\x87", G::SeasonWeather, {}, 0, 24, false, 40,
         {L(E::E53_SkyBackdrop, S(BackdropStyle::GoldenHour)), L(E::E05_SummerBreeze)}, {SK::Butterfly, SK::Dove}});
    add({"weather-midnight", "Midnight", "N\xE1\xBB\xAD" "a \xC4\x91\xC3\xAAm", "\xF0\x9F\x8C\x99", G::SeasonWeather, {}, 0, 24, false, 40,
         {L(E::E14_Stardust), L(E::E53_SkyBackdrop, S(BackdropStyle::FullMoon))}, {SK::Moon, SK::GoldStar, SK::Candle}});
    add({"weather-after-rain", "After Rain", "Sau c\xC6\xA1n m\xC6\xB0" "a", "\xF0\x9F\x8C\x88", G::SeasonWeather, {}, 0, 24, false, 40,
         {L(E::E12_Rainbow), L(E::E07_Rain, 0, [](EffectParams& p) { p.density = 0.1; })}, {SK::WaterDroplet, SK::Sprout}});
    add({"weather-windy", "Windy Day", "Ng\xC3\xA0y gi\xC3\xB3", "\xF0\x9F\x8C\xAC", G::SeasonWeather, {}, 0, 24, false, 40,
         {L(E::E06_AutumnLeaves, 0, [](EffectParams& p) { p.windStrength = 0.9; }), L(E::E05_SummerBreeze)}, {SK::AutumnLeaf, SK::PaperPlane}});
    add({"weather-ocean", "Ocean Breeze", "Gi\xC3\xB3 bi\xE1\xBB\x83n", "\xF0\x9F\x8C\x8A", G::SeasonWeather, {}, 0, 24, false, 40,
         {L(E::E54_ScreenAtmosphere, S(AtmosphereStyle::OceanShimmer)), L(E::E17_Bubbles)}, {SK::SeaCreature, SK::Jellyfish, SK::GoldenCarp}});

    // 4. Sky and fantasy: by hand, except the two big meteor showers (off unless the user turns them on).
    add({"sky-aurora", "Aurora Borealis", "C\xE1\xBB\xB1" "c quang", "\xF0\x9F\x8C\x8C", G::Celestial, {}, 0, 24, false, 40,
         {L(E::E15_Aurora), L(E::E14_Stardust)}, {SK::GoldStar, SK::Moon}});
    add({"sky-meteor", "Meteor Shower", "M\xC6\xB0" "a sao b\xC4\x83ng", "\xE2\x98\x84", G::Celestial,
         {Fx(8, 12, 0, 1), Fx(12, 13, 0, 1)}, 0, 24, false, 45,
         {L(E::E14_Stardust, 0, [](EffectParams& p) { p.shootingRatio = 0.35; })}, {SK::GoldStar, SK::Moon}});
    add({"sky-eclipse", "Solar Eclipse", "Nh\xE1\xBA\xADt th\xE1\xBB\xB1" "c", "\xF0\x9F\x8C\x91", G::Celestial, {}, 0, 24, false, 40,
         {L(E::E53_SkyBackdrop, S(BackdropStyle::SolarEclipse))}, {SK::Moon, SK::GoldStar}});
    add({"sky-blood-moon", "Blood Moon", "Tr\xC4\x83ng m\xC3\xA1u", "\xF0\x9F\x94\xB4", G::Celestial, {}, 0, 24, false, 40,
         {L(E::E53_SkyBackdrop, S(BackdropStyle::BloodMoon)), L(E::E09_Fog, 0, [](EffectParams& p) { p.tintRgb = 0x7F1D1D; p.density = 0.3; })},
         {SK::Moon, SK::Bat}});
    add({"sky-solar-system", "Solar System", "H\xE1\xBB\x87 M\xE1\xBA\xB7t Tr\xE1\xBB\x9Di", "\xF0\x9F\xAA\x90", G::Celestial, {}, 0, 24, false, 40,
         {L(E::E53_SkyBackdrop, S(BackdropStyle::SolarSystem))}, {SK::Planet, SK::Moon, SK::GoldStar}});
    add({"sky-milky-way", "Milky Way", "D\xE1\xBA\xA3i Ng\xC3\xA2n H\xC3\xA0", "\xE2\x9C\xA8", G::Celestial, {}, 0, 24, false, 40,
         {L(E::E53_SkyBackdrop, S(BackdropStyle::MilkyWay)), L(E::E14_Stardust)}, {SK::GoldStar, SK::Planet}});
    add({"sky-black-hole", "Black Hole", "H\xE1\xBB\x91 \xC4\x91" "en", "\xF0\x9F\x95\xB3", G::Celestial, {}, 0, 24, false, 40,
         {L(E::E53_SkyBackdrop, S(BackdropStyle::BlackHole)), L(E::E14_Stardust)}, {SK::Planet, SK::GoldStar}});
    add({"sky-stardust", "Stardust", "B\xE1\xBB\xA5i sao", "\xF0\x9F\x8C\x9F", G::Celestial, {}, 0, 24, false, 40,
         {L(E::E14_Stardust), L(E::E44_ParticleAttraction)}, {SK::GoldStar}});
    add({"sky-enchanted-forest", "Enchanted Forest", "Khu r\xE1\xBB\xABng ph\xC3\xA9p thu\xE1\xBA\xADt", "\xF0\x9F\x8D\x84", G::Celestial, {}, 0, 24, false, 40,
         {L(E::E13_Fireflies), L(E::E49_ThemedDrift, S(DriftStyle::GlowSpore), [](EffectParams& p) { p.density = 0.3; })},
         {SK::Sprout, SK::Butterfly, SK::CrystalCluster}});
    add({"sky-deep-ocean", "Deep Ocean", "\xC4\x90\xC3\xA1y \xC4\x91\xE1\xBA\xA1i d\xC6\xB0\xC6\xA1ng", "\xF0\x9F\xAA\xBC", G::Celestial, {}, 0, 24, false, 40,
         {L(E::E18_Underwater), L(E::E50_Flyers, S(FlyerStyle::Jellyfish))}, {SK::Jellyfish, SK::SeaCreature, SK::GoldenCarp}});
    add({"sky-butterfly-dream", "Butterfly Dream", "Gi\xE1\xBA\xA5" "c m\xC6\xA1 b\xC6\xB0\xE1\xBB\x9Bm", "\xF0\x9F\xA6\x8B", G::Celestial, {}, 0, 24, false, 40,
         {L(E::E24_Butterflies)}, {SK::Butterfly, SK::TulipPetal}});
    add({"sky-crystal", "Crystal Realm", "V\xC6\xB0\xC6\xA1ng qu\xE1\xBB\x91" "c pha l\xC3\xAA", "\xF0\x9F\x92\x8E", G::Celestial, {}, 0, 24, false, 40,
         {L(E::E51_LedgeDecor, S(DecorStyle::CrystalCluster)), L(E::E19_MagicDust)}, {SK::CrystalCluster, SK::CrystalHeart}});
    add({"sky-celestial", "Celestial", "Thi\xC3\xAAn gi\xE1\xBB\x9Bi", "\xF0\x9F\x95\x8A", G::Celestial, {}, 0, 24, false, 40,
         {L(E::E49_ThemedDrift, S(DriftStyle::WhiteFeather), [](EffectParams& p) { p.density = 0.25; }), L(E::E53_SkyBackdrop, S(BackdropStyle::Halo))},
         {SK::WhiteFeather, SK::Halo, SK::Dove}});
    add({"sky-whale", "Sky Whale", "C\xC3\xA1 voi bay", "\xF0\x9F\x90\x8B", G::Celestial, {}, 0, 24, false, 40,
         {L(E::E50_Flyers, S(FlyerStyle::SkyWhale)), L(E::E53_SkyBackdrop, S(BackdropStyle::AncientClouds))}, {SK::SkyWhale, SK::AncientCloud}});

    // 5. Personal: turned on by the user's own dates (personalEventThemeId), never by the shared calendar.
    add({"me-birthday", "Birthday", "Sinh nh\xE1\xBA\xADt", "\xF0\x9F\x8E\x82", G::Personal, {}, 0, 24, false, 95,
         {L(E::E32_Birthday), L(E::E55_TextBanner, S(BannerStyle::Greeting))}, {SK::BirthdayCake, SK::BalloonSprite, SK::PartyHat, SK::GiftBox},
         "Ch\xC3\xBA" "c m\xE1\xBB\xAB" "ng sinh nh\xE1\xBA\xADt"});
    add({"me-anniversary", "Anniversary", "Ng\xC3\xA0y k\xE1\xBB\xB7 ni\xE1\xBB\x87m", "\xF0\x9F\x92\x9E", G::Personal, {}, 0, 24, false, 95,
         {L(E::E31_ValentinesDay), L(E::E55_TextBanner, S(BannerStyle::Greeting))}, {SK::Rose, SK::Heart, SK::GiftBox, SK::Candle},
         "Ch\xC3\xBA" "c m\xE1\xBB\xAB" "ng ng\xC3\xA0y k\xE1\xBB\xB7 ni\xE1\xBB\x87m"});
    add({"me-graduation", "Graduation", "T\xE1\xBB\x91t nghi\xE1\xBB\x87p", "\xF0\x9F\x8E\x93", G::Personal, {}, 0, 24, false, 95,
         {L(E::E29_NewYear), L(E::E49_ThemedDrift, S(DriftStyle::GraduationCap), [](EffectParams& p) { p.density = 0.2; }),
          L(E::E55_TextBanner, S(BannerStyle::Greeting))},
         {SK::GraduationCap, SK::GiftBox, SK::BalloonSprite}, "Ch\xC3\xBA" "c m\xE1\xBB\xAB" "ng t\xE1\xBB\x91t nghi\xE1\xBB\x87p"});
    add({"me-countdown", "Countdown", "\xC4\x90\xE1\xBA\xBFm ng\xC6\xB0\xE1\xBB\xA3" "c", "\xE2\x8F\xB3", G::Personal, {}, 0, 24, false, 95,
         {L(E::E55_TextBanner, S(BannerStyle::Countdown)), L(E::E46_Fireworks, S(FireworkStyle::Classic), [](EffectParams& p) { p.density = 0.3; })},
         {SK::Firecracker, SK::BalloonSprite, SK::GoldStar}});
    add({"me-surprise", "Surprise Day", "Ng\xC3\xA0y b\xE1\xBA\xA5t ng\xE1\xBB\x9D", "\xF0\x9F\x8E\x81", G::Personal, {}, 0, 24, false, 95,
         {L(E::E29_NewYear), L(E::E55_TextBanner, S(BannerStyle::Greeting))}, {SK::GiftBox, SK::BalloonSprite, SK::PartyHat}});
    add({"me-first-launch", "Velora Anniversary", "K\xE1\xBB\xB7 ni\xE1\xBB\x87m ng\xC3\xA0y \xC4\x91\xE1\xBA\xA7u d\xC3\xB9ng Velora", "\xF0\x9F\xA5\xB3", G::Personal, {}, 0, 24, false, 94,
         {L(E::E29_NewYear), L(E::E55_TextBanner, S(BannerStyle::Greeting))}, {SK::PartyHat, SK::BirthdayCake, SK::BalloonSprite},
         "Tr\xC3\xB2n m\xE1\xBB\x99t n\xC4\x83m c\xC3\xB9ng Velora"});
    add({"me-morning", "Morning Greeting", "Ch\xC3\xA0o bu\xE1\xBB\x95i s\xC3\xA1ng", "\xF0\x9F\x8C\x85", G::Personal, {}, 0, 24, false, 96,
         {L(E::E05_SummerBreeze), L(E::E55_TextBanner, S(BannerStyle::Greeting))}, {SK::Dove, SK::Butterfly},
         "Ch\xC3\xA0o bu\xE1\xBB\x95i s\xC3\xA1ng"});

    // 6. Tech.
    add({"tech-digital-rain", "Digital Rain", "M\xC6\xB0" "a k\xC3\xBD t\xE1\xBB\xB1", "\xF0\x9F\x92\xBB", G::Tech, {}, 0, 24, false, 40,
         {L(E::E20_DigitalRain)}, {SK::PixelCoin, SK::PixelCritter}});
    add({"tech-cyberpunk", "Cyberpunk", "Cyberpunk", "\xF0\x9F\x8C\x83", G::Tech, {}, 0, 24, false, 40,
         {L(E::E07_Rain, 0, [](EffectParams& p) { p.tintRgb = 0xF472B6; }), L(E::E54_ScreenAtmosphere, S(AtmosphereStyle::NeonEdges))},
         {SK::PixelCritter, SK::CrystalCluster}});
    add({"tech-vhs", "Retro VHS", "B\xC4\x83ng VHS c\xE1\xBB\xA9", "\xF0\x9F\x93\xBC", G::Tech, {}, 0, 24, false, 40,
         {L(E::E54_ScreenAtmosphere, S(AtmosphereStyle::Scanlines))}, {SK::PixelCritter}});
    add({"tech-pixel-world", "Pixel World", "Th\xE1\xBA\xBF gi\xE1\xBB\x9Bi pixel", "\xF0\x9F\x91\xBE", G::Tech, {}, 0, 24, false, 40,
         {L(E::E52_Walkers, S(WalkerStyle::PixelCritter))}, {SK::PixelCritter, SK::PixelCoin}});
    add({"tech-arcade", "Arcade", "Arcade", "\xF0\x9F\x95\xB9", G::Tech, {}, 0, 24, false, 40,
         {L(E::E49_ThemedDrift, S(DriftStyle::PixelCoin), [](EffectParams& p) { p.density = 0.25; }), L(E::E52_Walkers, S(WalkerStyle::PixelCritter))},
         {SK::PixelCoin, SK::PixelCritter}});
    add({"tech-liquid-glass", "Liquid Glass", "K\xC3\xADnh l\xE1\xBB\x8Fng", "\xF0\x9F\x92\xA7", G::Tech, {}, 0, 24, false, 40,
         {L(E::E07_Rain, 1)}, {SK::WaterDroplet, SK::Bubble}});
    add({"tech-digital-ocean", "Digital Ocean", "\xC4\x90\xE1\xBA\xA1i d\xC6\xB0\xC6\xA1ng d\xE1\xBB\xAF li\xE1\xBB\x87u", "\xF0\x9F\x8C\x90", G::Tech, {}, 0, 24, false, 40,
         {L(E::E54_ScreenAtmosphere, S(AtmosphereStyle::DataWaves))}, {SK::Jellyfish, SK::PixelCoin}});
    add({"tech-music", "Music Reactive", "Theo nh\xE1\xBA\xA1" "c", "\xF0\x9F\x8E\xB5", G::Tech, {}, 0, 24, false, 40,
         {L(E::E57_MusicPulse)}, {SK::GoldStar, SK::BalloonSprite}});
    add({"tech-quantum", "Quantum", "L\xC6\xB0\xE1\xBB\xA3ng t\xE1\xBB\xAD", "\xE2\x9A\x9B", G::Tech, {}, 0, 24, false, 40,
         {L(E::E56_QuantumLinks)}, {SK::CrystalCluster, SK::Planet}});
    add({"tech-terminal", "Terminal", "Terminal", "\xE2\x8C\xA8", G::Tech, {}, 0, 24, false, 40,
         {L(E::E20_DigitalRain, S(DigitalRainStyle::Terminal))}, {SK::PixelCritter}});
    return t;
}

}  // namespace

const std::vector<ThemeDescriptor>& themeCatalog() {
    static const std::vector<ThemeDescriptor> kThemes = buildCatalog();
    return kThemes;
}

const ThemeDescriptor* themeById(std::string_view id) {
    for (const auto& t : themeCatalog())
        if (id == t.id) return &t;
    return nullptr;
}

const char* themeGroupNameVi(ThemeGroup g) {
    switch (g) {
    case ThemeGroup::VietnamHoliday: return "L\xE1\xBB\x85 Vi\xE1\xBB\x87t Nam";
    case ThemeGroup::International: return "L\xE1\xBB\x85 qu\xE1\xBB\x91" "c t\xE1\xBA\xBF";
    case ThemeGroup::SeasonWeather: return "M\xC3\xB9" "a v\xC3\xA0 th\xE1\xBB\x9Di ti\xE1\xBA\xBFt";
    case ThemeGroup::Celestial: return "B\xE1\xBA\xA7u tr\xE1\xBB\x9Di v\xC3\xA0 huy\xE1\xBB\x81n \xE1\xBA\xA3o";
    case ThemeGroup::Personal: return "C\xC3\xA1 nh\xC3\xA2n";
    case ThemeGroup::Tech: return "C\xC3\xB4ng ngh\xE1\xBB\x87";
    case ThemeGroup::Count: break;
    }
    return "";
}

const char* themeGroupNameEn(ThemeGroup g) {
    switch (g) {
    case ThemeGroup::VietnamHoliday: return "Vietnamese holidays";
    case ThemeGroup::International: return "International";
    case ThemeGroup::SeasonWeather: return "Seasons and weather";
    case ThemeGroup::Celestial: return "Sky and fantasy";
    case ThemeGroup::Personal: return "Personal";
    case ThemeGroup::Tech: return "Tech";
    case ThemeGroup::Count: break;
    }
    return "";
}

bool themeAutoEnabled(const EffectsConfig& cfg, const ThemeDescriptor& t) {
    for (const auto& o : cfg.themeAuto)
        if (o.themeId == t.id) return o.autoOn;
    return t.autoByDefault;
}

bool themeDateActive(const ThemeDescriptor& t, const LocalWallClock& w) {
    const SolarDate today{w.year, w.month, w.day};
    for (const auto& r : t.when) {
        // The window that holds today, with the first day from firstDayFromHour and the last day until lastDayUntilHour.
        const auto win = nextWindow(r, today);
        if (!win || today < win->first || win->last < today) continue;
        if (today == win->first && w.hour < t.firstDayFromHour) continue;
        if (today == win->last && w.hour >= t.lastDayUntilHour) continue;
        return true;
    }
    return false;
}

std::optional<SolarDate> themeNextDate(const ThemeDescriptor& t, SolarDate today) {
    std::optional<SolarDate> best;
    for (const auto& r : t.when) {
        const auto win = nextWindow(r, today);
        if (!win) continue;
        const SolarDate start = std::max(win->first, today);
        if (!best || start < *best) best = start;
    }
    return best;
}

const char* personalEventThemeId(const PersonalEvent& e) {
    if (!e.themeId.empty() && themeById(e.themeId)) return themeById(e.themeId)->id;
    switch (e.kind) {
    case PersonalEventKind::Birthday: return "me-birthday";
    case PersonalEventKind::Anniversary: return "me-anniversary";
    case PersonalEventKind::Graduation: return "me-graduation";
    case PersonalEventKind::Countdown: return "me-countdown";
    case PersonalEventKind::Surprise: return "me-surprise";
    }
    return "me-surprise";
}

bool personalEventActive(const PersonalEvent& e, const LocalWallClock& w) {
    if (!e.enabled || !isValidMonthDay(e.month, e.day)) return false;
    if (e.kind == PersonalEventKind::Countdown) {
        const int year = e.year != 0 ? e.year : w.year;
        const SolarDate d = clampToMonth(year, e.month, e.day);
        LocalWallClock target{d.year, d.month, d.day, e.hour, e.minute, 0};
        long long now = localSeconds(w);
        long long at = localSeconds(target);
        if (e.year == 0 && at + 3600 < now) {  // every year: this year's moment has passed, count to next year's
            const SolarDate n = clampToMonth(year + 1, e.month, e.day);
            at = localSeconds({n.year, n.month, n.day, e.hour, e.minute, 0});
        }
        return now >= at - 86400 && now < at + 3600;
    }
    if (e.year != 0 && e.year != w.year) return false;
    const SolarDate d = clampToMonth(w.year, e.month, e.day);  // 29 Feb on 28 Feb in a common year
    return d.month == w.month && d.day == w.day;
}

std::vector<const ThemeDescriptor*> activeThemes(const EffectsConfig& cfg, const RuleEvaluation& eval) {
    std::vector<const ThemeDescriptor*> out;
    auto add = [&](std::string_view id) {
        const ThemeDescriptor* t = id.empty() ? nullptr : themeById(id);
        if (t && std::find(out.begin(), out.end(), t) == out.end()) out.push_back(t);
    };
    add(eval.themeId);
    for (const auto& id : cfg.manualThemeIds) add(id);
    return out;
}

std::vector<EffectLayerConfig> composeEffectiveLayers(const EffectsConfig& cfg, const RuleEvaluation& eval) {
    std::vector<EffectLayerConfig> out;
    const auto themes = activeThemes(cfg, eval);
    if (!themes.empty()) {
        for (const auto* theme : themes)
            for (const auto& l : theme->layers) {
                const bool dup = std::any_of(out.begin(), out.end(), [&](const EffectLayerConfig& o) {
                    return o.effectId == l.effectId && o.params.style == l.params.style;
                });
                if (!dup && out.size() < kMaxEffectiveLayers) out.push_back(l);
            }
    } else if (eval.ruleMatched && eval.automatedEffect) {
        EffectLayerConfig autoLayer;
        autoLayer.effectId = *eval.automatedEffect;
        autoLayer.enabled = true;
        autoLayer.params = descriptorOf(*eval.automatedEffect).defaults;
        out.push_back(std::move(autoLayer));
    } else {
        for (const auto& l : cfg.layers)
            if (l.enabled && out.size() < kMaxPresetLayers) out.push_back(l);
    }
    for (const auto& l : cfg.motionLayers)
        if (l.enabled && out.size() < kMaxEffectiveLayers) out.push_back(l);
    for (const auto& l : cfg.cursorLayers)
        if (l.enabled && out.size() < kMaxEffectiveLayers) out.push_back(l);
    return out;
}

}  // namespace mc::effects
