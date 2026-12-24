#!/usr/bin/env python3
"""Compare the C++ implementation (build/dump) with hijridate, date by date.

    python3 tests/compare_with_hijridate.py build/dump [--hijridate-src DIR]

Covers every Gregorian day 1924-01-01..2077-12-31 (including invalid dates and
days just outside the supported range), every Hijri (year, month, day) from 1342
to 1501 including invalid ones, month lengths and weekdays, all names in all
languages, and today's date. Exits non-zero on any difference.

Names are compared after the spelling corrections listed in NAME_FIXES of
tools/gen_hijri_data.py (the generator applies them when it writes the data).
"""

import argparse
import subprocess
import sys
import typing
from pathlib import Path


def main() -> int:
    parser = argparse.ArgumentParser()
    parser.add_argument("binary", help="path of the compiled tests/dump program")
    parser.add_argument("--hijridate-src", metavar="DIR", help="directory containing the hijridate package")
    args = parser.parse_args()
    if args.hijridate_src:
        sys.path.insert(0, args.hijridate_src)
    from hijridate import Gregorian, Hijri, locales

    sys.path.insert(0, str(Path(__file__).resolve().parent.parent / "tools"))
    from gen_hijri_data import NAME_FIXES, fix_name  # the corrections the data was generated with

    def ymd(y, m, d):
        return f"{y:04d}-{m:02d}-{d:02d}"

    def expected_lines():
        for y in range(1924, 2078):
            for m in range(1, 13):
                for d in range(1, 32):
                    try:
                        h = Gregorian(y, m, d).to_hijri()
                        yield f"G {ymd(y, m, d)} H {ymd(h.year, h.month, h.day)}"
                    except (OverflowError, ValueError):
                        yield f"G {ymd(y, m, d)} -"
        for y in range(1342, 1502):
            for m in range(0, 14):
                for d in range(0, 32):
                    try:
                        g = Hijri(y, m, d).to_gregorian()
                        yield f"H {ymd(y, m, d)} G {ymd(g.year, g.month, g.day)}"
                    except (OverflowError, ValueError):
                        yield f"H {ymd(y, m, d)} -"
        for y in range(1342, 1502):
            for m in range(0, 14):
                try:
                    first = Hijri(y, m, 1)
                    g = first.to_gregorian()
                    yield f"M {y:04d}-{m:02d} {first.month_length()} {first.isoweekday()} {ymd(g.year, g.month, g.day)}"
                except (OverflowError, ValueError):
                    yield f"M {y:04d}-{m:02d} -"
        for lang in list(typing.get_args(locales.Language)) + ["xx"]:
            try:
                notation, gnotation = Hijri.notation(lang), Gregorian.notation(lang)
            except ValueError:
                yield f"N {lang} -"
                continue
            yield f"N {lang} notation {notation}"
            yield f"N {lang} gnotation {gnotation}"
            for i in range(12):
                yield f"N {lang} hm{i + 1} {fix_name(lang, Hijri(1445, i + 1, 1).month_name(lang))}"
            for i in range(12):
                yield f"N {lang} gm{i + 1} {fix_name(lang, Gregorian(2024, i + 1, 1).month_name(lang))}"
            for i in range(7):  # 2024-01-01 is a Monday
                yield f"N {lang} d{i + 1} {fix_name(lang, Gregorian(2024, 1, i + 1).day_name(lang))}"

    def today_line():
        g = Gregorian.today()
        h = g.to_hijri()
        return f"T H {ymd(h.year, h.month, h.day)} G {ymd(g.year, g.month, g.day)}"

    today_before = today_line()
    result = subprocess.run([args.binary], capture_output=True, text=True, encoding="utf-8", check=True)
    today_after = today_line()
    actual = result.stdout.splitlines()
    expected = list(expected_lines())

    # The last line is "today"; accept either side of a midnight rollover.
    if actual and actual[-1] in (today_before, today_after):
        expected.append(actual[-1])
    else:
        expected.append(today_before)

    mismatches = [(i, e, a) for i, (e, a) in enumerate(zip(expected, actual)) if e != a]
    print(f"compared {min(len(expected), len(actual))} lines "
          f"(Gregorian->Hijri, Hijri->Gregorian, month info, names, today)")
    if len(expected) != len(actual):
        print(f"DIFFERENT LINE COUNT: hijridate {len(expected)}, C++ {len(actual)}")
    for i, e, a in mismatches[:10]:
        print(f"line {i + 1}:\n  hijridate: {e}\n  C++:       {a}")
    if mismatches or len(expected) != len(actual):
        print(f"FAILED: {len(mismatches)} differing lines")
        return 1
    print("OK: the C++ implementation matches hijridate exactly")
    return 0


if __name__ == "__main__":
    sys.exit(main())
