#pragma once
// Pure calendar for event themes (26-EVENT-THEMES.md): Vietnamese lunar dates, Easter, nth weekday, date windows.
// No <windows.h>; every function is deterministic and tested in tests/unit_tests.cpp.
#include <compare>
#include <cstddef>
#include <cstdint>
#include <optional>

namespace mc::effects {

struct SolarDate {
    int year = 2026, month = 1, day = 1;
    auto operator<=>(const SolarDate&) const = default;
};

struct LunarDate {
    int year = 2026, month = 1, day = 1;
    bool leap = false;
    bool operator==(const LunarDate&) const = default;
};

// Days since 1970-01-01 (proleptic Gregorian) and back.
long long daysFromCivil(SolarDate d);
SolarDate civilFromDays(long long days);
SolarDate addDays(SolarDate d, int n);
int weekdayOf(SolarDate d);  // 0 = Sunday .. 6 = Saturday

// Vietnamese lunar calendar (UTC+7), Ho Ngoc Duc's astronomical method. nullopt outside years 1900..2199.
std::optional<LunarDate> solarToLunarVN(SolarDate d);
// nullopt when that lunar day does not exist (a leap month the year lacks, or day 30 of a 29-day month).
std::optional<SolarDate> lunarToSolarVN(LunarDate d);

enum class DateRuleKind : std::uint8_t { Fixed, Lunar, NthWeekday, Easter, Table };

struct DateRule {
    DateRuleKind kind = DateRuleKind::Fixed;
    int month = 1, day = 1;              // Fixed: Gregorian anchor; Lunar: lunar anchor (day 30 falls back to 29)
    int weekday = 0, nth = 1;            // NthWeekday: 0 = Sunday..6, nth 1..5 or -1 = last
    int spanBefore = 0, spanAfter = 0;   // window around the anchor, in days; Easter: offset by spanBefore/After
    const SolarDate* table = nullptr;    // Table: one anchor per year, from a cited source
    std::size_t tableSize = 0;
};

struct DateWindow {
    SolarDate anchor, first, last;
};

bool isActiveOn(const DateRule& r, SolarDate today);
// The window that contains `from`, or the first one after it, within about two years. nullopt for none (Table past its end).
std::optional<DateWindow> nextWindow(const DateRule& r, SolarDate from);
std::optional<SolarDate> nextOccurrence(const DateRule& r, SolarDate from);  // anchor of nextWindow
SolarDate easterSunday(int year);
SolarDate clampToMonth(int year, int month, int day);  // 29 Feb in a common year -> 28 Feb
int daysInMonth(int year, int month);

}  // namespace mc::effects
