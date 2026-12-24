// Prints the result of every conversion for a grid of dates (inside and just
// outside the supported range, valid and invalid). tests/compare_with_hijridate.py
// produces the same text with hijridate and compares.
#include <cstdio>
#include <string>

#include "Hijri.hpp"

using namespace hijri;

int main() {
    for (int y = 1924; y <= 2077; ++y)
        for (int m = 1; m <= 12; ++m)
            for (int d = 1; d <= 31; ++d) {
                Date h;
                if (toHijri({y, m, d}, &h))
                    std::printf("G %04d-%02d-%02d H %04d-%02d-%02d\n", y, m, d, h.year, h.month, h.day);
                else
                    std::printf("G %04d-%02d-%02d -\n", y, m, d);
            }

    for (int y = 1342; y <= 1501; ++y)
        for (int m = 0; m <= 13; ++m)
            for (int d = 0; d <= 31; ++d) {
                Date g;
                if (toGregorian({y, m, d}, &g))
                    std::printf("H %04d-%02d-%02d G %04d-%02d-%02d\n", y, m, d, g.year, g.month, g.day);
                else
                    std::printf("H %04d-%02d-%02d -\n", y, m, d);
            }

    for (int y = 1342; y <= 1501; ++y)
        for (int m = 0; m <= 13; ++m) {
            MonthInfo mi;
            if (monthInfo(y, m, &mi))
                std::printf("M %04d-%02d %d %d %04d-%02d-%02d\n", y, m, mi.length, mi.first_weekday,
                            mi.first_gregorian.year, mi.first_gregorian.month, mi.first_gregorian.day);
            else
                std::printf("M %04d-%02d -\n", y, m);
        }

    for (const char* lang : {"en", "ar", "bn", "tr", "xx"}) {
        Names n;
        if (!loadNames(lang, &n)) {
            std::printf("N %s -\n", lang);
            continue;
        }
        std::printf("N %s notation %s\nN %s gnotation %s\n", lang, n.hijri_notation.c_str(), lang,
                    n.gregorian_notation.c_str());
        for (int i = 0; i < 12; ++i) std::printf("N %s hm%d %s\n", lang, i + 1, n.hijri_months[i].c_str());
        for (int i = 0; i < 12; ++i) std::printf("N %s gm%d %s\n", lang, i + 1, n.gregorian_months[i].c_str());
        for (int i = 0; i < 7; ++i) std::printf("N %s d%d %s\n", lang, i + 1, n.weekdays[i].c_str());
    }

    Date h, g;
    if (today(&h, &g))
        std::printf("T H %04d-%02d-%02d G %04d-%02d-%02d\n", h.year, h.month, h.day, g.year, g.month, g.day);
    else
        std::printf("T -\n");
    return 0;
}
