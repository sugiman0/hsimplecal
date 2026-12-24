#include "Config.hpp"

#include <algorithm>
#include <cctype>
#include <cstdlib>
#include <fstream>
#include <iostream>

#include "Hijri.hpp"

namespace {

std::string trim(const std::string& s) {
    const char* ws = " \t\r\n";
    const auto first = s.find_first_not_of(ws);
    if (first == std::string::npos) return "";
    const auto last = s.find_last_not_of(ws);
    return s.substr(first, last - first + 1);
}

std::string lower(std::string s) {
    std::transform(s.begin(), s.end(), s.begin(),
                   [](unsigned char c) { return std::tolower(c); });
    return s;
}

bool parseBool(const std::string& v, bool fallback) {
    const std::string s = lower(v);
    if (s == "1" || s == "true" || s == "yes" || s == "on") return true;
    if (s == "0" || s == "false" || s == "no" || s == "off") return false;
    return fallback;
}

int parseInt(const std::string& v, int fallback) {
    char* end = nullptr;
    const long n = std::strtol(v.c_str(), &end, 10);
    return (end != v.c_str() && *end == '\0') ? static_cast<int>(n) : fallback;
}

// Accepts "monday", "mon", "sunday", ... or a number 1 (Monday) .. 7 (Sunday).
int parseWeekday(const std::string& v, int fallback) {
    static const char* const names[] = {"mon", "tue", "wed", "thu", "fri", "sat", "sun"};
    const std::string s = lower(v).substr(0, 3);
    for (int i = 0; i < 7; ++i) {
        if (s == names[i]) return i + 1;
    }
    const int n = parseInt(v, 0);
    return (n >= 1 && n <= 7) ? n : fallback;
}

}  // namespace

Config& Config::get() {
    static Config instance;
    return instance;
}

Config::Config() {
    std::string found;

    // First $XDG_CONFIG_HOME (usually ~/.config) ...
    gchar* user = g_build_filename(g_get_user_config_dir(), "hsimplecal", "config", nullptr);
    if (g_file_test(user, G_FILE_TEST_EXISTS)) found = user;
    g_free(user);

    // ... then $XDG_CONFIG_DIRS (usually /etc/xdg).
    if (found.empty()) {
        for (const gchar* const* dir = g_get_system_config_dirs(); dir && *dir; ++dir) {
            gchar* path = g_build_filename(*dir, "hsimplecal", "config", nullptr);
            if (g_file_test(path, G_FILE_TEST_EXISTS)) found = path;
            g_free(path);
            if (!found.empty()) break;
        }
    }

    if (!found.empty()) load(found);
}

void Config::load(const std::string& file) {
    std::ifstream in(file);
    std::string line;
    while (std::getline(in, line)) {
        line = trim(line);
        if (line.empty() || line[0] == '#') continue;
        const auto eq = line.find('=');
        if (eq == std::string::npos) continue;
        apply(trim(line.substr(0, eq)), trim(line.substr(eq + 1)));
    }
}

void Config::apply(const std::string& key, const std::string& v) {
    if (key == "show_calendar") show_calendar = parseBool(v, true);
    else if (key == "show_timezones") show_timezones = parseBool(v, false);
    else if (key == "clock_format") clock_format = v;
    else if (key == "clock_label") clocks.push_back({v, ""});
    else if (key == "clock_tz") {
        if (clocks.empty()) clocks.push_back({"", ""});
        clocks.back().timezone = v;
    }
    else if (key == "mark_today") mark_today = parseBool(v, true);
    else if (key == "external_viewer") external_viewer = v;
    else if (key == "show_week_numbers") show_week_numbers = parseBool(v, false);
    else if (key == "close_on_unfocus") close_on_unfocus = parseBool(v, false);
    else if (key == "close_on_mouseleave") close_on_mouseleave = parseBool(v, false);
    else if (key == "force_lang") force_lang = v;
    else if (key == "mainwindow_decorated") mainwindow_decorated = parseBool(v, false);
    else if (key == "mainwindow_keep_above") mainwindow_keep_above = parseBool(v, true);
    else if (key == "mainwindow_sticky") mainwindow_sticky = parseBool(v, false);
    else if (key == "mainwindow_skip_taskbar") mainwindow_skip_taskbar = parseBool(v, true);
    else if (key == "mainwindow_resizable") mainwindow_resizable = parseBool(v, true);
    else if (key == "mainwindow_position") {
        const std::string s = lower(v);
        mainwindow_position = s == "center" ? GTK_WIN_POS_CENTER
                            : s == "mouse"  ? GTK_WIN_POS_MOUSE
                                            : GTK_WIN_POS_NONE;
    }
    else if (key == "mainwindow_xoffset") mainwindow_xoffset = parseInt(v, 0);
    else if (key == "mainwindow_yoffset") mainwindow_yoffset = parseInt(v, 0);
    else if (key == "hijri_lang") hijri_lang = lower(v).substr(0, 2);
    else if (key == "hijri_offset") {
        const int days = parseInt(v, hijri::kMaxDayOffset + 1);  // not a number: rejected below
        if (days >= -hijri::kMaxDayOffset && days <= hijri::kMaxDayOffset) {
            hijri_offset = days;
        } else {
            std::cerr << "hsimplecal: hijri_offset must be a whole number from -" << hijri::kMaxDayOffset
                      << " to " << hijri::kMaxDayOffset << "; ignoring '" << v << "'\n";
        }
    }
    else if (key == "show_gregorian") show_gregorian = parseBool(v, true);
    else if (key == "week_start") week_start = parseWeekday(v, 7);
}
