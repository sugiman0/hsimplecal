#include "Hijri.hpp"

#include <algorithm>
#include <cctype>
#include <ctime>

#include "HijriData.hpp"

namespace hijri {
namespace {

using namespace hijri_data;

int g_day_offset = 0;  // see setDayOffset()

// The data holds Reduced Julian Day numbers (RJD = JDN - 2400000), the same
// unit hijridate uses. The RJD of 1970-01-01 is 40588.
constexpr long kRjdOfUnixEpoch = 40588;
constexpr long kJdnOffset = 2400000;

// Days since 1970-01-01 of a proleptic Gregorian date (H. Hinnant's algorithm).
long daysFromCivil(long y, int m, int d) {
    y -= m <= 2;
    const long era = (y >= 0 ? y : y - 399) / 400;
    const unsigned yoe = static_cast<unsigned>(y - era * 400);
    const unsigned doy = static_cast<unsigned>((153 * (m > 2 ? m - 3 : m + 9) + 2) / 5 + d - 1);
    const unsigned doe = yoe * 365 + yoe / 4 - yoe / 100 + doy;
    return era * 146097 + static_cast<long>(doe) - 719468;
}

Date civilFromDays(long z) {
    z += 719468;
    const long era = (z >= 0 ? z : z - 146096) / 146097;
    const unsigned doe = static_cast<unsigned>(z - era * 146097);
    const unsigned yoe = (doe - doe / 1460 + doe / 36524 - doe / 146096) / 365;
    const long y = static_cast<long>(yoe) + era * 400;
    const unsigned doy = doe - (365 * yoe + yoe / 4 - yoe / 100);
    const unsigned mp = (5 * doy + 2) / 153;
    const int d = static_cast<int>(doy - (153 * mp + 2) / 5 + 1);
    const int m = static_cast<int>(mp < 10 ? mp + 3 : mp - 9);
    return {static_cast<int>(y + (m <= 2)), m, d};
}

bool isLeapYear(int y) { return (y % 4 == 0 && y % 100 != 0) || y % 400 == 0; }

int gregorianMonthLength(int y, int m) {
    static const int length[] = {31, 28, 31, 30, 31, 30, 31, 31, 30, 31, 30, 31};
    return (m == 2 && isLeapYear(y)) ? 29 : length[m - 1];
}

bool validGregorian(const Date& g) {
    return g.year >= 1 && g.month >= 1 && g.month <= 12 && g.day >= 1 &&
           g.day <= gregorianMonthLength(g.year, g.month);
}

// <0, 0, >0 like strcmp, comparing (year, month, day).
int compare(const Date& a, const int b[3]) {
    if (a.year != b[0]) return a.year < b[0] ? -1 : 1;
    if (a.month != b[1]) return a.month < b[1] ? -1 : 1;
    if (a.day != b[2]) return a.day < b[2] ? -1 : 1;
    return 0;
}

long toRjd(const Date& g) { return daysFromCivil(g.year, g.month, g.day) + kRjdOfUnixEpoch; }
Date fromRjd(long rjd) { return civilFromDays(rjd - kRjdOfUnixEpoch); }

// Index of a Hijri month in kMonthStarts, or -1 outside the supported years
// or for a month that is not 1-12.
int monthIndex(int year, int month) {
    if (year < kFirstYear || year > kLastYear || month < 1 || month > 12) return -1;
    return (year - kFirstYear) * 12 + month - 1;
}

}  // namespace

void setDayOffset(int days) { g_day_offset = days; }

Range supportedRange() {
    const Date min{kGregorianMin[0], kGregorianMin[1], kGregorianMin[2]};
    const Date max{kGregorianMax[0], kGregorianMax[1], kGregorianMax[2]};
    return {kFirstYear, kLastYear, fromRjd(toRjd(min) - g_day_offset), fromRjd(toRjd(max) - g_day_offset)};
}

bool today(Date* hijri_out, Date* gregorian_out) {
    tzset();
    const time_t now = time(nullptr);
    struct tm local;
    if (!localtime_r(&now, &local)) return false;
    const Date g{local.tm_year + 1900, local.tm_mon + 1, local.tm_mday};
    if (!toHijri(g, hijri_out)) return false;
    *gregorian_out = g;
    return true;
}

bool toHijri(const Date& g, Date* out) {
    if (!validGregorian(g)) return false;
    const int rjd = static_cast<int>(toRjd(g)) + g_day_offset;  // the Umm al-Qura day to look up
    const Date looked_up = fromRjd(rjd);
    if (compare(looked_up, kGregorianMin) < 0 || compare(looked_up, kGregorianMax) > 0) return false;
    // The last month that starts on or before this day.
    const int* const first = kMonthStarts;
    const long index = (std::upper_bound(first, first + kMonthStartCount, rjd) - first) - 1;
    if (index < 0 || index >= kMonthStartCount - 1) return false;  // not reachable inside the range
    out->year = kFirstYear + static_cast<int>(index / 12);
    out->month = static_cast<int>(index % 12) + 1;
    out->day = rjd - kMonthStarts[index] + 1;
    return true;
}

bool toGregorian(const Date& h, Date* out) {
    const int index = monthIndex(h.year, h.month);
    if (index < 0) return false;
    const int length = kMonthStarts[index + 1] - kMonthStarts[index];
    if (h.day < 1 || h.day > length) return false;
    *out = fromRjd(kMonthStarts[index] + h.day - 1 - g_day_offset);
    return true;
}

bool monthInfo(int year, int month, MonthInfo* out) {
    const int index = monthIndex(year, month);
    if (index < 0) return false;
    const long first_rjd = kMonthStarts[index] - g_day_offset;  // local first day of the month
    out->length = kMonthStarts[index + 1] - kMonthStarts[index];
    out->first_weekday = static_cast<int>((first_rjd + kJdnOffset) % 7) + 1;  // JDN % 7: 0 = Monday
    out->first_gregorian = fromRjd(first_rjd);
    return true;
}

bool weekNumber(const Date& h, int week_start, int* week) {
    const int index = monthIndex(h.year, h.month);
    if (index < 0 || week_start < 1 || week_start > 7) return false;
    if (h.day < 1 || h.day > kMonthStarts[index + 1] - kMonthStarts[index]) return false;

    // All values are local (offset-adjusted) Reduced Julian Days.
    const auto startOfWeek = [week_start](long rjd) {
        const int weekday = static_cast<int>((rjd + kJdnOffset) % 7) + 1;
        return rjd - (weekday - week_start + 7) % 7;
    };
    // 1 Muharram of year y. For kLastYear + 1 this reads the end sentinel.
    const auto newYear = [](int y) {
        return static_cast<long>(kMonthStarts[(y - kFirstYear) * 12]) - g_day_offset;
    };

    const long week_begin = startOfWeek(kMonthStarts[index] + h.day - 1 - g_day_offset);
    int year = h.year;
    if (newYear(year + 1) < week_begin + 7) ++year;  // this week contains the next 1 Muharram
    *week = static_cast<int>((week_begin - startOfWeek(newYear(year))) / 7) + 1;
    return true;
}

bool loadNames(const std::string& language, Names* out) {
    // Like hijridate: only the first two letters count, case-insensitively.
    if (language.size() < 2) return false;
    const std::string tag = {static_cast<char>(std::tolower(static_cast<unsigned char>(language[0]))),
                             static_cast<char>(std::tolower(static_cast<unsigned char>(language[1])))};

    for (const Locale& locale : kLocales) {
        if (tag != locale.tag) continue;
        out->hijri_notation = locale.hijri_notation;
        out->gregorian_notation = locale.gregorian_notation;
        for (int i = 0; i < 12; ++i) {
            out->hijri_months[i] = locale.hijri_months[i];
            out->gregorian_months[i] = locale.gregorian_months[i];
        }
        for (int i = 0; i < 7; ++i) out->weekdays[i] = locale.weekdays[i];
        return true;
    }
    return false;
}

}  // namespace hijri
