#!/usr/bin/env python3
"""Generate src/HijriData.hpp from the hijridate Python package.

hsimplecal does not need Python or hijridate to build or run: the Umm al-Qura
month table and the localized month/day names are compiled in. This script is
only for maintainers, to refresh that data from a newer hijridate release:

    python3 tools/gen_hijri_data.py                              # installed hijridate
    python3 tools/gen_hijri_data.py --hijridate-src /path/to/hijridate/src
    make regen [HIJRIDATE_SRC=/path/to/hijridate/src]            # same, via make

Everything is read through hijridate's own API (ummalqura constants, and
Hijri / Gregorian month_name, day_name, notation), so nothing is transcribed by
hand. The only changes made to hijridate's data are the spelling corrections in
NAME_FIXES below. Afterwards run `make check` to compare the C++ conversion with
hijridate (it applies the same corrections to hijridate's names).
"""

import argparse
import importlib.metadata
import re
import sys
import typing
from pathlib import Path

DEFAULT_OUTPUT = Path(__file__).resolve().parent.parent / "src" / "HijriData.hpp"

# Spelling corrections applied to hijridate's names before they are written to the
# header: (language, text as hijridate spells it, corrected text, reason).
# A correction that no longer matches anything (because hijridate fixed the name
# upstream) is reported and harmless.
NAME_FIXES = [
    ("ar",
     "\u0625\u062b\u0646\u064a\u0646",   # Arabic "Monday" as hijridate spells it: ...hamza qat' (U+0625)
     "\u0627\u062b\u0646\u064a\u0646",   # standard spelling: plain alef (hamza wasl, U+0627)
     "Monday: standard spelling uses hamza wasl (plain alef U+0627), not hamza qat' (U+0625)"),
]

applied_fixes = {i: 0 for i in range(len(NAME_FIXES))}  # how often each correction matched


def fix_name(language: str, name: str) -> str:
    """Return `name` with the corrections for `language` from NAME_FIXES applied."""
    for index, (lang, wrong, right, _reason) in enumerate(NAME_FIXES):
        if lang == language and wrong in name:
            name = name.replace(wrong, right)
            applied_fixes[index] += 1
    return name


def cstr(text: str) -> str:
    """C++ string literal. Non-ASCII stays as UTF-8 (the header is UTF-8)."""
    out = []
    for ch in text:
        if ch == "\\":
            out.append("\\\\")
        elif ch == '"':
            out.append('\\"')
        elif ord(ch) < 32:
            raise ValueError(f"control character in {text!r}")
        else:
            out.append(ch)
    return '"' + "".join(out) + '"'


def detect_version(src_dir: str | None) -> str:
    if src_dir:  # a source checkout: src/ sits next to pyproject.toml
        pyproject = Path(src_dir).resolve().parent / "pyproject.toml"
        if pyproject.exists():
            match = re.search(r'^version\s*=\s*"([^"]+)"', pyproject.read_text(), re.M)
            if match:
                return match.group(1)
    try:
        return importlib.metadata.version("hijridate")
    except importlib.metadata.PackageNotFoundError:
        return "unknown"


def main() -> int:
    parser = argparse.ArgumentParser(description=__doc__.split("\n")[0])
    parser.add_argument("--hijridate-src", metavar="DIR",
                        help="directory that contains the 'hijridate' package "
                             "(e.g. src/ of a checkout); default: the installed package")
    parser.add_argument("-o", "--output", type=Path, default=DEFAULT_OUTPUT)
    args = parser.parse_args()

    if args.hijridate_src:
        sys.path.insert(0, args.hijridate_src)
    try:
        from hijridate import Gregorian, Hijri, locales, ummalqura
    except ImportError as exc:
        print(f"cannot import hijridate: {exc}\n"
              "install it (pip install hijridate) or pass --hijridate-src DIR", file=sys.stderr)
        return 1

    import hijridate
    version = detect_version(args.hijridate_src)
    print(f"hijridate {version} from {Path(hijridate.__file__).parent}", file=sys.stderr)

    (first_year, _, _), (last_year, _, _) = ummalqura.HIJRI_RANGE
    greg_min, greg_max = ummalqura.GREGORIAN_RANGE
    starts = list(ummalqura.MONTH_STARTS)
    offset = ummalqura.HIJRI_OFFSET

    expected = (last_year - first_year + 1) * 12 + 1  # every month + the end sentinel
    if len(starts) != expected or offset != (first_year - 1) * 12:
        print(f"unexpected table layout: {len(starts)} entries, offset {offset}", file=sys.stderr)
        return 1

    languages = typing.get_args(locales.Language)
    if not languages:
        print("cannot determine hijridate's supported languages", file=sys.stderr)
        return 1

    locales_data = []
    for lang in languages:
        locales_data.append({
            "tag": lang,
            "hijri_notation": Hijri.notation(lang),
            "gregorian_notation": Gregorian.notation(lang),
            "hijri_months": [fix_name(lang, Hijri(first_year, m, 1).month_name(lang)) for m in range(1, 13)],
            "gregorian_months": [fix_name(lang, Gregorian(2024, m, 1).month_name(lang)) for m in range(1, 13)],
            # 2024-01-01 is a Monday
            "weekdays": [fix_name(lang, Gregorian(2024, 1, d).day_name(lang)) for d in range(1, 8)],
        })
    for index, (lang, _wrong, _right, reason) in enumerate(NAME_FIXES):
        if applied_fixes[index]:
            print(f"correction applied ({lang}, {applied_fixes[index]}x): {reason}", file=sys.stderr)
        else:
            print(f"note: correction for {lang} not needed any more (hijridate already has it right): {reason}",
                  file=sys.stderr)
    correction_comments = [f"//   {lang}: {reason}"
                           for index, (lang, _w, _r, reason) in enumerate(NAME_FIXES) if applied_fixes[index]]

    lines = [
        "// GENERATED FILE - DO NOT EDIT.",
        f"// Generated by tools/gen_hijri_data.py from hijridate {version}",
        "// (https://github.com/dralshehri/hijridate), MIT License, Copyright (c) Mohammed Alshehri.",
        "// Umm al-Qura month starts and localized month/day names. See third_party/LICENSE-hijridate.",
        *(["// Spelling corrections applied to hijridate's names (NAME_FIXES in the generator):"]
          + correction_comments if correction_comments else []),
        "// Refresh with:  make regen [HIJRIDATE_SRC=/path/to/hijridate/src]",
        "#ifndef HIJRI_DATA_HPP",
        "#define HIJRI_DATA_HPP",
        "",
        "namespace hijri_data {",
        "",
        f"// Supported range, inclusive: {first_year}-01-01 AH .. {last_year}-12-30 AH.",
        f"inline constexpr int kFirstYear = {first_year};",
        f"inline constexpr int kLastYear = {last_year};",
        f"// Same range in the Gregorian calendar (year, month, day).",
        f"inline constexpr int kGregorianMin[3] = {{{greg_min[0]}, {greg_min[1]}, {greg_min[2]}}};",
        f"inline constexpr int kGregorianMax[3] = {{{greg_max[0]}, {greg_max[1]}, {greg_max[2]}}};",
        "",
        "// Reduced Julian Day (JDN - 2400000) of the first day of every Hijri month,",
        f"// one row per year from {first_year}, plus one final entry: the first day of the",
        f"// month after {last_year}-12 (it gives the length of the last month).",
        "inline constexpr int kMonthStarts[] = {",
    ]
    for i in range(0, len(starts) - 1, 12):
        row = ", ".join(str(v) for v in starts[i:i + 12])
        lines.append(f"    /* {first_year + i // 12} */ {row},")
    lines.append(f"    /* end */ {starts[-1]}")
    lines += [
        "};",
        "inline constexpr int kMonthStartCount = sizeof(kMonthStarts) / sizeof(kMonthStarts[0]);",
        "",
        "struct Locale {",
        "    const char* tag;",
        "    const char* hijri_notation;",
        "    const char* gregorian_notation;",
        "    const char* hijri_months[12];",
        "    const char* gregorian_months[12];",
        "    const char* weekdays[7];  // Monday .. Sunday",
        "};",
        "",
        "inline constexpr Locale kLocales[] = {",
    ]
    for loc in locales_data:
        lines += [
            "    {",
            f"        {cstr(loc['tag'])}, {cstr(loc['hijri_notation'])}, {cstr(loc['gregorian_notation'])},",
            "        {" + ", ".join(cstr(n) for n in loc["hijri_months"]) + "},",
            "        {" + ", ".join(cstr(n) for n in loc["gregorian_months"]) + "},",
            "        {" + ", ".join(cstr(n) for n in loc["weekdays"]) + "},",
            "    },",
        ]
    lines += [
        "};",
        "inline constexpr int kLocaleCount = sizeof(kLocales) / sizeof(kLocales[0]);",
        "",
        "}  // namespace hijri_data",
        "",
        "#endif",
        "",
    ]
    args.output.write_text("\n".join(lines), encoding="utf-8")
    print(f"wrote {args.output} ({len(starts)} month starts, languages: {', '.join(languages)})",
          file=sys.stderr)
    return 0


if __name__ == "__main__":
    sys.exit(main())
