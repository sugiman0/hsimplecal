#include "Timezones.hpp"

#include <cstdlib>
#include <ctime>

#include "Config.hpp"
#include "Digits.hpp"

namespace {

// Formats `now` in `timezone` (a TZ string such as ":Europe/London"; empty
// means local time) using the strftime format from the config.
std::string formatTime(time_t now, const std::string& timezone) {
    const Config& cfg = Config::get();
    struct tm tm_buf;
    char out[128];

    if (timezone.empty()) {
        localtime_r(&now, &tm_buf);
        strftime(out, sizeof(out), cfg.clock_format.c_str(), &tm_buf);
        return out;
    }

    const char* old = getenv("TZ");
    const bool had_tz = old != nullptr;
    const std::string saved = had_tz ? old : "";

    setenv("TZ", timezone.c_str(), 1);
    tzset();
    localtime_r(&now, &tm_buf);
    strftime(out, sizeof(out), cfg.clock_format.c_str(), &tm_buf);  // before restoring: %Z

    if (had_tz) setenv("TZ", saved.c_str(), 1);
    else unsetenv("TZ");
    tzset();
    return out;
}

// Eastern Arabic digits are "weak" characters for the Unicode bidi algorithm: in a
// left-to-right layout, numbers separated by a space or a hyphen would be displayed
// right-to-left ("%Y-%m-%d %H:%M" would show the time first). A left-to-right mark
// before each number keeps the order written in clock_format. Right-to-left layouts
// already read correctly, and the other languages' digits are not affected.
std::string keepWrittenOrder(const std::string& text) {
    if (Config::get().hijri_lang != "ar" ||
        gtk_widget_get_default_direction() == GTK_TEXT_DIR_RTL) {
        return text;
    }
    std::string out;
    bool in_number = false;
    for (const char c : text) {
        const bool digit = c >= '0' && c <= '9';
        if (digit && !in_number) out += "\xE2\x80\x8E";  // U+200E LEFT-TO-RIGHT MARK
        out += c;
        in_number = digit;
    }
    return out;
}

}  // namespace

Timezones::Timezones() {
    box_ = gtk_box_new(GTK_ORIENTATION_VERTICAL, 0);

    for (const ClockInfo& clock : Config::get().clocks) {
        GtkWidget* row = gtk_box_new(GTK_ORIENTATION_HORIZONTAL, 0);
        GtkWidget* name = gtk_label_new(clock.label.c_str());
        GtkWidget* time = gtk_label_new(clock.timezone.c_str());
        gtk_box_pack_start(GTK_BOX(row), name, FALSE, FALSE, 10);
        gtk_box_pack_end(GTK_BOX(row), time, FALSE, FALSE, 10);
        gtk_box_pack_start(GTK_BOX(box_), row, FALSE, FALSE, 0);
        rows_.push_back({clock.timezone, time});
    }
    updateTime();
}

void Timezones::updateTime() {
    const time_t now = time(nullptr);
    for (const Row& row : rows_) {
        // Same digits as the calendar. (The clock labels are the user's own text.)
        const std::string text = digits::localize(keepWrittenOrder(formatTime(now, row.timezone)));
        gtk_label_set_text(GTK_LABEL(row.time_label), text.c_str());
    }
}
