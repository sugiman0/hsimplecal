#include "Digits.hpp"

#include "Config.hpp"

namespace digits {

std::string localize(const std::string& text) {
    static const char* const arabic[] = {"٠", "١", "٢", "٣", "٤", "٥", "٦", "٧", "٨", "٩"};
    static const char* const bengali[] = {"০", "১", "২", "৩", "৪", "৫", "৬", "৭", "৮", "৯"};
    const std::string& lang = Config::get().hijri_lang;
    const char* const* table = lang == "ar" ? arabic : lang == "bn" ? bengali : nullptr;
    if (!table) return text;

    std::string out;
    for (const char c : text) {  // bytes of non-ASCII UTF-8 characters pass through
        if (c >= '0' && c <= '9') out += table[c - '0'];
        else out += c;
    }
    return out;
}

std::string number(int value) { return localize(std::to_string(value)); }

}  // namespace digits
