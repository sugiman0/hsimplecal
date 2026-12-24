// Hijri <-> Gregorian conversion (Umm al-Qura calendar) and localized names.
//
// A C++ implementation of hijridate's conversion on top of the data in
// HijriData.hpp, which is generated from the hijridate package by
// tools/gen_hijri_data.py. No Python is needed to build or run hsimplecal;
// `make check` compares this code with hijridate for every supported date.
#ifndef HIJRI_HPP
#define HIJRI_HPP

#include <string>

namespace hijri {

struct Date {
    int year = 0;
    int month = 0;  // 1-12 in both calendars
    int day = 0;
};

inline bool operator==(const Date& a, const Date& b) {
    return a.year == b.year && a.month == b.month && a.day == b.day;
}

struct MonthInfo {
    int length = 0;         // days in the Hijri month (29 or 30)
    int first_weekday = 1;  // ISO weekday of the 1st: Monday = 1 ... Sunday = 7
    Date first_gregorian;   // Gregorian date of the 1st
};

struct Names {
    std::string hijri_notation;       // "AH"
    std::string gregorian_notation;   // "CE"
    std::string hijri_months[12];
    std::string gregorian_months[12];
    std::string weekdays[7];          // Monday ... Sunday (full names)
};

// Moon-sighting adjustment, in days, applied to every function below: the Hijri
// date of a Gregorian day is Umm al-Qura's date for (day + offset). Use +1 if the
// month began a day earlier locally than in Umm al-Qura, -1 if a day later.
// The default, 0, is plain Umm al-Qura.
inline constexpr int kMaxDayOffset = 2;
void setDayOffset(int days);

// The supported range, inclusive (currently 1343-01-01 AH .. 1500-12-30 AH).
struct Range {
    int first_hijri_year;
    int last_hijri_year;
    Date gregorian_min;
    Date gregorian_max;
};
Range supportedRange();

// All of these return false when the date is invalid or outside the supported
// range.
bool today(Date* hijri, Date* gregorian);  // today in the local time zone
bool toHijri(const Date& gregorian, Date* out);
bool toGregorian(const Date& hijri, Date* out);
bool monthInfo(int year, int month, MonthInfo* out);

// Week of the Hijri year for the week (starting on `week_start`, ISO 1 = Monday
// .. 7 = Sunday) that contains `hijri`. Week 1 is the week containing 1 Muharram,
// so the last days of a year can already be in week 1 of the next one.
bool weekNumber(const Date& hijri, int week_start, int* week);

// Localized names; `language` is one of the codes in the data (en, ar, bn, tr).
// Returns false for an unsupported language.
bool loadNames(const std::string& language, Names* out);

}  // namespace hijri

#endif
