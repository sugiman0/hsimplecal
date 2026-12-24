// Digits in the script that goes with `hijri_lang`: Eastern Arabic-Indic for "ar",
// Bengali for "bn"; plain ASCII digits for the other languages. Used by both the
// calendar and the world clocks.
#ifndef DIGITS_HPP
#define DIGITS_HPP

#include <string>

namespace digits {

std::string localize(const std::string& text);  // converts every ASCII digit in `text`
std::string number(int value);

}  // namespace digits

#endif
