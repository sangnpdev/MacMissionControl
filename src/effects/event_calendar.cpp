#include "effects/event_calendar.h"

#include <algorithm>
#include <cmath>

namespace mc::effects {

namespace {

constexpr double kPi = 3.14159265358979323846;
constexpr double kTimeZone = 7.0;  // Vietnam, UTC+7

long long ifloor(double v) { return static_cast<long long>(std::floor(v)); }

// Julian day number of a Gregorian date.
long long jdFromDate(int dd, int mm, int yy) {
    const long long a = (14 - mm) / 12;
    const long long y = yy + 4800 - a;
    const long long m = mm + 12 * a - 3;
    return dd + (153 * m + 2) / 5 + 365 * y + y / 4 - y / 100 + y / 400 - 32045;
}

SolarDate jdToDate(long long jd) {
    // 1970-01-01 is JD 2440588.
    return civilFromDays(jd - 2440588);
}

// Julian day of the k-th new moon after 1900-01-01 (Jean Meeus, Astronomical Algorithms).
double newMoon(long long k) {
    const double T = double(k) / 1236.85;
    const double T2 = T * T, T3 = T2 * T, dr = kPi / 180.0;
    double jd1 = 2415020.75933 + 29.53058868 * double(k) + 0.0001178 * T2 - 0.000000155 * T3;
    jd1 += 0.00033 * std::sin((166.56 + 132.87 * T - 0.009173 * T2) * dr);
    const double M = 359.2242 + 29.10535608 * double(k) - 0.0000333 * T2 - 0.00000347 * T3;
    const double Mpr = 306.0253 + 385.81691806 * double(k) + 0.0107306 * T2 + 0.00001236 * T3;
    const double F = 21.2964 + 390.67050646 * double(k) - 0.0016528 * T2 - 0.00000239 * T3;
    double c1 = (0.1734 - 0.000393 * T) * std::sin(M * dr) + 0.0021 * std::sin(2 * dr * M);
    c1 = c1 - 0.4068 * std::sin(Mpr * dr) + 0.0161 * std::sin(dr * 2 * Mpr);
    c1 = c1 - 0.0004 * std::sin(dr * 3 * Mpr);
    c1 = c1 + 0.0104 * std::sin(dr * 2 * F) - 0.0051 * std::sin(dr * (M + Mpr));
    c1 = c1 - 0.0074 * std::sin(dr * (M - Mpr)) + 0.0004 * std::sin(dr * (2 * F + M));
    c1 = c1 - 0.0004 * std::sin(dr * (2 * F - M)) - 0.0006 * std::sin(dr * (2 * F + Mpr));
    c1 = c1 + 0.0010 * std::sin(dr * (2 * F - Mpr)) + 0.0005 * std::sin(dr * (2 * Mpr + M));
    const double deltat = T < -11 ? 0.001 + 0.000839 * T + 0.0002261 * T2 - 0.00000845 * T3 - 0.000000081 * T * T3
                                  : -0.000278 + 0.000265 * T + 0.000262 * T2;
    return jd1 + c1 - deltat;
}

double sunLongitude(double jdn) {
    const double T = (jdn - 2451545.0) / 36525.0;
    const double T2 = T * T, dr = kPi / 180.0;
    const double M = 357.52910 + 35999.05030 * T - 0.0001559 * T2 - 0.00000048 * T * T2;
    const double L0 = 280.46645 + 36000.76983 * T + 0.0003032 * T2;
    double DL = (1.914600 - 0.004817 * T - 0.000014 * T2) * std::sin(dr * M);
    DL += (0.019993 - 0.000101 * T) * std::sin(dr * 2 * M) + 0.000290 * std::sin(dr * 3 * M);
    double L = (L0 + DL) * dr;
    L -= kPi * 2 * std::floor(L / (kPi * 2));
    return L;
}

long long newMoonDay(long long k) { return ifloor(newMoon(k) + 0.5 + kTimeZone / 24.0); }

int sunSector(long long dayNumber) {  // 0..11, which 30-degree sector of the ecliptic the sun is in
    return int(ifloor(sunLongitude(double(dayNumber) - 0.5 - kTimeZone / 24.0) / kPi * 6.0));
}

// The day lunar month 11 (the one holding the winter solstice) of Gregorian year yy begins.
long long lunarMonth11(int yy) {
    const double off = double(jdFromDate(31, 12, yy)) - 2415021.0;
    const long long k = ifloor(off / 29.530588853);
    long long nm = newMoonDay(k);
    if (sunSector(nm) >= 9) nm = newMoonDay(k - 1);
    return nm;
}

int leapMonthOffset(long long a11) {
    const long long k = ifloor((double(a11) - 2415021.076998695) / 29.530588853 + 0.5);
    int last = 0, i = 1;
    int arc = sunSector(newMoonDay(k + i));
    do {
        last = arc;
        ++i;
        arc = sunSector(newMoonDay(k + i));
    } while (arc != last && i < 14);
    return i - 1;
}

bool inSupportedRange(int year) { return year >= 1900 && year <= 2199; }

std::optional<SolarDate> anchorFor(const DateRule& r, int year) {
    switch (r.kind) {
    case DateRuleKind::Fixed: return clampToMonth(year, r.month, r.day);
    case DateRuleKind::Lunar: {
        auto s = lunarToSolarVN({year, r.month, r.day, false});
        if (!s && r.day == 30) s = lunarToSolarVN({year, r.month, 29, false});
        return s;
    }
    case DateRuleKind::NthWeekday: {
        if (r.month < 1 || r.month > 12 || r.weekday < 0 || r.weekday > 6) return std::nullopt;
        if (r.nth > 0) {
            const SolarDate first{year, r.month, 1};
            const int shift = (r.weekday - weekdayOf(first) + 7) % 7;
            const int day = 1 + shift + (r.nth - 1) * 7;
            if (day > daysInMonth(year, r.month)) return std::nullopt;
            return SolarDate{year, r.month, day};
        }
        const SolarDate last{year, r.month, daysInMonth(year, r.month)};
        return addDays(last, -((weekdayOf(last) - r.weekday + 7) % 7));
    }
    case DateRuleKind::Easter: return easterSunday(year);
    case DateRuleKind::Table:
        for (std::size_t i = 0; i < r.tableSize; ++i)
            if (r.table[i].year == year) return r.table[i];
        return std::nullopt;
    }
    return std::nullopt;
}

std::optional<DateWindow> windowFor(const DateRule& r, int year) {
    const auto a = anchorFor(r, year);
    if (!a) return std::nullopt;
    return DateWindow{*a, addDays(*a, -r.spanBefore), addDays(*a, r.spanAfter)};
}

}  // namespace

long long daysFromCivil(SolarDate d) {
    // Howard Hinnant's days_from_civil.
    const long long y = d.year - (d.month <= 2 ? 1 : 0);
    const long long era = (y >= 0 ? y : y - 399) / 400;
    const long long yoe = y - era * 400;
    const long long mp = (d.month + 9) % 12;
    const long long doy = (153 * mp + 2) / 5 + d.day - 1;
    const long long doe = yoe * 365 + yoe / 4 - yoe / 100 + doy;
    return era * 146097 + doe - 719468;
}

SolarDate civilFromDays(long long z) {
    z += 719468;
    const long long era = (z >= 0 ? z : z - 146096) / 146097;
    const long long doe = z - era * 146097;
    const long long yoe = (doe - doe / 1460 + doe / 36524 - doe / 146096) / 365;
    const long long doy = doe - (365 * yoe + yoe / 4 - yoe / 100);
    const long long mp = (5 * doy + 2) / 153;
    const int d = int(doy - (153 * mp + 2) / 5 + 1);
    const int m = int(mp < 10 ? mp + 3 : mp - 9);
    return {int(yoe + era * 400 + (m <= 2 ? 1 : 0)), m, d};
}

SolarDate addDays(SolarDate d, int n) { return civilFromDays(daysFromCivil(d) + n); }

int weekdayOf(SolarDate d) {
    const long long z = daysFromCivil(d);
    return int(((z % 7) + 7 + 4) % 7);  // 1970-01-01 was a Thursday
}

int daysInMonth(int year, int month) {
    static constexpr int kDays[] = {31, 28, 31, 30, 31, 30, 31, 31, 30, 31, 30, 31};
    if (month < 1 || month > 12) return 30;
    const bool leap = (year % 4 == 0 && year % 100 != 0) || year % 400 == 0;
    return month == 2 && leap ? 29 : kDays[month - 1];
}

SolarDate clampToMonth(int year, int month, int day) {
    month = std::clamp(month, 1, 12);
    return {year, month, std::clamp(day, 1, daysInMonth(year, month))};
}

std::optional<LunarDate> solarToLunarVN(SolarDate s) {
    if (!inSupportedRange(s.year) || s.month < 1 || s.month > 12 || s.day < 1 || s.day > daysInMonth(s.year, s.month))
        return std::nullopt;
    const long long dayNumber = jdFromDate(s.day, s.month, s.year);
    const long long k = ifloor((double(dayNumber) - 2415021.076998695) / 29.530588853);
    long long monthStart = newMoonDay(k + 1);
    if (monthStart > dayNumber) monthStart = newMoonDay(k);
    long long a11 = lunarMonth11(s.year);
    long long b11 = a11;
    int lunarYear;
    if (a11 >= monthStart) {
        lunarYear = s.year;
        a11 = lunarMonth11(s.year - 1);
    } else {
        lunarYear = s.year + 1;
        b11 = lunarMonth11(s.year + 1);
    }
    const int lunarDay = int(dayNumber - monthStart + 1);
    const int diff = int(ifloor(double(monthStart - a11) / 29.0));
    bool leap = false;
    int lunarMonth = diff + 11;
    if (b11 - a11 > 365) {
        const int leapDiff = leapMonthOffset(a11);
        if (diff >= leapDiff) {
            lunarMonth = diff + 10;
            leap = diff == leapDiff;
        }
    }
    if (lunarMonth > 12) lunarMonth -= 12;
    if (lunarMonth >= 11 && diff < 4) lunarYear -= 1;
    return LunarDate{lunarYear, lunarMonth, lunarDay, leap};
}

std::optional<SolarDate> lunarToSolarVN(LunarDate l) {
    if (!inSupportedRange(l.year) || l.month < 1 || l.month > 12 || l.day < 1 || l.day > 30) return std::nullopt;
    long long a11, b11;
    if (l.month < 11) {
        a11 = lunarMonth11(l.year - 1);
        b11 = lunarMonth11(l.year);
    } else {
        a11 = lunarMonth11(l.year);
        b11 = lunarMonth11(l.year + 1);
    }
    int off = l.month - 11;
    if (off < 0) off += 12;
    if (b11 - a11 > 365) {
        const int leapOff = leapMonthOffset(a11);
        int leapMonth = leapOff - 2;
        if (leapMonth < 0) leapMonth += 12;
        if (l.leap && l.month != leapMonth) return std::nullopt;
        if (l.leap || off >= leapOff) off += 1;
    } else if (l.leap) {
        return std::nullopt;
    }
    const long long k = ifloor(0.5 + (double(a11) - 2415021.076998695) / 29.530588853);
    const long long monthStart = newMoonDay(k + off);
    const SolarDate out = jdToDate(monthStart + l.day - 1);
    if (l.day == 30) {  // a 29-day month has no day 30
        const auto back = solarToLunarVN(out);
        if (!back || back->month != l.month || back->day != 30) return std::nullopt;
    }
    return out;
}

SolarDate easterSunday(int year) {
    // Anonymous Gregorian algorithm (Meeus/Jones/Butcher).
    const int a = year % 19, b = year / 100, c = year % 100, d = b / 4, e = b % 4;
    const int f = (b + 8) / 25, g = (b - f + 1) / 3;
    const int h = (19 * a + b - d - g + 15) % 30;
    const int i = c / 4, k = c % 4;
    const int l = (32 + 2 * e + 2 * i - h - k) % 7;
    const int m = (a + 11 * h + 22 * l) / 451;
    const int month = (h + l - 7 * m + 114) / 31;
    const int day = ((h + l - 7 * m + 114) % 31) + 1;
    return {year, month, day};
}

bool isActiveOn(const DateRule& r, SolarDate today) {
    // A window may start in the previous Gregorian year (lunar 29/12) or end in the next one.
    for (int y = today.year - 1; y <= today.year + 1; ++y) {
        const auto w = windowFor(r, y);
        if (w && w->first <= today && today <= w->last) return true;
    }
    return false;
}

std::optional<DateWindow> nextWindow(const DateRule& r, SolarDate from) {
    for (int y = from.year - 1; y <= from.year + 2; ++y) {
        const auto w = windowFor(r, y);
        if (w && w->last >= from) return w;
    }
    return std::nullopt;
}

std::optional<SolarDate> nextOccurrence(const DateRule& r, SolarDate from) {
    const auto w = nextWindow(r, from);
    if (!w) return std::nullopt;
    return w->anchor;
}

}  // namespace mc::effects
