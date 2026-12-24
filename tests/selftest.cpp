// Self-contained checks of src/Hijri.cpp that need no Python.
// The authoritative comparison with hijridate is tests/compare_with_hijridate.py.
#include <cstdio>
#include <vector>

#include "Hijri.hpp"

using namespace hijri;

static int g_failures = 0;
#define CHECK(cond, ...)                                          \
    do {                                                          \
        if (!(cond)) {                                            \
            ++g_failures;                                         \
            std::printf("FAIL line %d: %s  ", __LINE__, #cond);   \
            std::printf(__VA_ARGS__);                             \
            std::printf("\n");                                    \
        }                                                         \
    } while (0)

static bool g2h(int y, int m, int d, Date* h) { return toHijri({y, m, d}, h); }

// The moon-sighting offset: with offset k, every Gregorian day must convert like
// plain Umm al-Qura converts the day k days later (offset 0 is what
// compare_with_hijridate.py verifies), and everything else must stay consistent.
static std::vector<Date> allDays() {
    std::vector<Date> days;  // every Gregorian day 1924..2077, in order (index 0 was a Tuesday)
    for (int y = 1924; y <= 2077; ++y)
        for (int m = 1; m <= 12; ++m) {
            static const int len[] = {31, 28, 31, 30, 31, 30, 31, 31, 30, 31, 30, 31};
            const bool leap = (y % 4 == 0 && y % 100 != 0) || y % 400 == 0;
            for (int d = 1; d <= len[m - 1] + (m == 2 && leap ? 1 : 0); ++d) days.push_back({y, m, d});
        }
    return days;
}

static void checkDayOffsets() {
    const std::vector<Date> days = allDays();
    const int n = static_cast<int>(days.size());

    setDayOffset(0);
    std::vector<Date> plain(n);  // year 0 = outside the range
    for (int i = 0; i < n; ++i)
        if (!toHijri(days[i], &plain[i])) plain[i] = Date{};

    for (int offset = -kMaxDayOffset; offset <= kMaxDayOffset; ++offset) {
        setDayOffset(offset);
        int bad = 0;
        for (int i = 0; i < n; ++i) {
            Date h;
            const bool ok = toHijri(days[i], &h);
            const Date want = (i + offset >= 0 && i + offset < n) ? plain[i + offset] : Date{};
            if (ok != (want.year != 0) || (ok && !(h == want))) ++bad;
            Date back;
            if (ok && !(toGregorian(h, &back) && back == days[i])) ++bad;
            if (ok && h.day == 1) {  // month start and weekday move with the offset
                MonthInfo mi;
                const int iso = (i + 1) % 7 + 1;  // 1924-01-01 was a Tuesday (2)
                if (!monthInfo(h.year, h.month, &mi) || !(mi.first_gregorian == days[i]) || mi.first_weekday != iso) ++bad;
            }
        }
        CHECK(bad == 0, "offset %+d: %d wrong days", offset, bad);

        const Range r = supportedRange();
        Date h;
        CHECK(toHijri(r.gregorian_min, &h) && h == Date({1343, 1, 1}), "offset %+d: first day of range", offset);
        CHECK(toHijri(r.gregorian_max, &h) && h == Date({1500, 12, 30}), "offset %+d: last day of range", offset);
    }

    // Umm al-Qura has 1 Ramadan 1448 on Monday 8 February 2027.
    Date g;
    setDayOffset(-1);  // the month began a day later locally
    CHECK(toGregorian({1448, 9, 1}, &g) && g == Date({2027, 2, 9}), "offset -1: 1 Ramadan 1448");
    setDayOffset(+1);  // the month began a day earlier locally
    CHECK(toGregorian({1448, 9, 1}, &g) && g == Date({2027, 2, 7}), "offset +1: 1 Ramadan 1448");
    setDayOffset(0);
}
static bool h2g(int y, int m, int d, Date* g) { return toGregorian({y, m, d}, g); }

// weekNumber() against a plain count: walk the supported days in order, begin a new
// week on `start`, number it 1 if it contains 1 Muharram, else previous + 1.
static void checkWeekNumbers() {
    const std::vector<Date> days = allDays();
    for (const int offset : {-2, -1, 0, 1, 2}) {
        setDayOffset(offset);
        for (int start = 1; start <= 7; ++start) {
            std::vector<Date> week;  // Hijri dates of the week being collected
            int number = 0, bad = 0, highest = 0, last_iso = 0;
            auto finish = [&](bool cut_off_by_end_of_data) {
                // The week the data ends in also holds 1 Muharram of the following year.
                bool new_year = cut_off_by_end_of_data;
                for (const Date& h : week) new_year = new_year || (h.month == 1 && h.day == 1);
                number = new_year ? 1 : number + 1;
                if (number > highest) highest = number;
                for (const Date& h : week) {
                    int got = 0;
                    if (!weekNumber(h, start, &got) || got != number) ++bad;
                }
                week.clear();
            };
            for (size_t i = 0; i < days.size(); ++i) {
                Date h;
                if (!toHijri(days[i], &h)) continue;
                last_iso = static_cast<int>((i + 1) % 7) + 1;
                if (last_iso == start && !week.empty()) finish(false);
                week.push_back(h);
            }
            finish(last_iso != (start + 5) % 7 + 1);
            CHECK(bad == 0 && highest == 51, "offset %+d, week start %d: %d wrong, highest week %d",
                  offset, start, bad, highest);
        }
    }
    setDayOffset(0);

    // 1 Muharram 1448 is a Tuesday (16 June 2026); its week is week 1 of 1448.
    int w = 0;
    CHECK(weekNumber({1448, 1, 1}, 7, &w) && w == 1, "week of 1 Muharram 1448: %d", w);
    CHECK(weekNumber({1447, 12, 29}, 7, &w) && w == 1, "end of 1447 already in week 1: %d", w);
    CHECK(weekNumber({1448, 7, 15}, 7, &w) && w == 28, "15 Rajab 1448 (Sunday start): %d", w);
    CHECK(!weekNumber({1448, 13, 1}, 7, &w) && !weekNumber({1448, 1, 1}, 0, &w), "invalid input");
}

int main() {
    Date d;

    // Anchor dates (values produced by hijridate 2.6.0).
    CHECK(g2h(2026, 12, 19, &d) && d == Date({1448, 7, 10}), "2026-12-19");
    CHECK(h2g(1448, 7, 1, &d) && d == Date({2026, 12, 10}), "1 Rajab 1448");
    CHECK(h2g(1448, 8, 1, &d) && d == Date({2027, 1, 9}), "1 Sha'ban 1448");
    CHECK(h2g(1448, 9, 1, &d) && d == Date({2027, 2, 8}), "1 Ramadan 1448");
    CHECK(g2h(1924, 8, 1, &d) && d == Date({1343, 1, 1}), "first supported day");
    CHECK(g2h(2077, 11, 16, &d) && d == Date({1500, 12, 30}), "last supported day");

    MonthInfo mi;
    CHECK(monthInfo(1448, 7, &mi) && mi.length == 30 && mi.first_weekday == 4 &&
              mi.first_gregorian == Date({2026, 12, 10}), "Rajab 1448 (Thursday, 30 days)");
    CHECK(monthInfo(1448, 9, &mi) && mi.length == 29 && mi.first_weekday == 1, "Ramadan 1448 (Monday, 29 days)");
    CHECK(monthInfo(1343, 1, &mi) && mi.first_weekday == 5, "1 Muharram 1343 was a Friday");
    CHECK(monthInfo(1500, 12, &mi) && mi.length == 30, "last month length (uses the end sentinel)");

    // Just outside the range, and invalid input.
    CHECK(!g2h(1924, 7, 31, &d), "day before the range");
    CHECK(!g2h(2077, 11, 17, &d), "day after the range");
    CHECK(!g2h(2026, 2, 30, &d), "invalid Gregorian date");
    CHECK(!h2g(1342, 12, 29, &d) && !h2g(1501, 1, 1, &d), "Hijri years outside the range");
    CHECK(!h2g(1448, 13, 1, &d) && !h2g(1448, 0, 1, &d), "invalid Hijri month");
    CHECK(!h2g(1448, 8, 31, &d) && !h2g(1448, 8, 0, &d), "invalid Hijri day");
    CHECK(!monthInfo(1448, 0, &mi) && !monthInfo(1448, 13, &mi) && !monthInfo(1501, 1, &mi), "monthInfo bounds");

    // Walk every Gregorian day of the range: each must map to the day after the
    // previous one (same month day+1, or day 1 of the next month at the end of
    // a month), and must convert back to the same Gregorian date.
    long days = 0;
    Date prev_h;
    bool have_prev = false;
    for (int y = 1924; y <= 2077; ++y) {
        for (int m = 1; m <= 12; ++m) {
            for (int day = 1; day <= 31; ++day) {
                Date h;
                if (!g2h(y, m, day, &h)) continue;
                ++days;
                Date back;
                CHECK(h2g(h.year, h.month, h.day, &back) && back == Date({y, m, day}), "round trip %d-%d-%d", y, m, day);
                if (have_prev) {
                    MonthInfo info;
                    monthInfo(prev_h.year, prev_h.month, &info);
                    const bool same_month = h.year == prev_h.year && h.month == prev_h.month && h.day == prev_h.day + 1;
                    const bool next_month = prev_h.day == info.length && h.day == 1 &&
                                            ((h.month == prev_h.month + 1 && h.year == prev_h.year) ||
                                             (prev_h.month == 12 && h.month == 1 && h.year == prev_h.year + 1));
                    CHECK(same_month || next_month, "consecutive days at %d-%d-%d", y, m, day);
                }
                prev_h = h;
                have_prev = true;
            }
        }
    }
    CHECK(days == 55991, "number of supported days: %ld (expected 79990 - 23999)", days);

    // Names.
    Names n;
    CHECK(loadNames("en", &n) && n.weekdays[0] == "Monday" && n.hijri_months[6] == "Rajab", "english names");
    CHECK(loadNames("AR", &n) && n.weekdays[0] == "الاثنين" && n.weekdays[6] == "الأحد", "arabic: Monday uses hamza wasl");
    CHECK(loadNames("bn", &n) && loadNames("tr", &n), "bn and tr exist");
    CHECK(!loadNames("xx", &n) && !loadNames("e", &n), "unsupported languages");

    Date h, g;
    CHECK(today(&h, &g), "today() is inside the supported range");

    checkDayOffsets();
    checkWeekNumbers();

    std::printf("selftest: %ld supported days walked, %s\n", days, g_failures ? "FAILED" : "all checks passed");
    return g_failures ? 1 : 0;
}
