// Configuration file, same "key = value" format as gsimplecal.
//
// Looked up in $XDG_CONFIG_HOME/hsimplecal/config (usually
// ~/.config/hsimplecal/config), then in $XDG_CONFIG_DIRS.
#ifndef CONFIG_HPP
#define CONFIG_HPP

#include <string>
#include <vector>

#include <gtk/gtk.h>

struct ClockInfo {
    std::string label;
    std::string timezone;  // empty = local time
};

class Config {
public:
    static Config& get();

    // --- options shared with gsimplecal -----------------------------------
    bool show_calendar = true;
    bool show_timezones = false;
    std::string clock_format = "%H:%M";
    std::vector<ClockInfo> clocks;
    bool mark_today = true;
    std::string external_viewer;
    bool show_week_numbers = false;
    bool close_on_unfocus = false;
    bool close_on_mouseleave = false;
    std::string force_lang;

    bool mainwindow_decorated = false;
    bool mainwindow_keep_above = true;
    bool mainwindow_sticky = false;
    bool mainwindow_skip_taskbar = true;
    bool mainwindow_resizable = true;
    GtkWindowPosition mainwindow_position = GTK_WIN_POS_MOUSE;
    int mainwindow_xoffset = 0;
    int mainwindow_yoffset = 0;

    // --- Hijri-specific options -------------------------------------------
    std::string hijri_lang = "en";  // en | ar | bn | tr
    int hijri_offset = 0;           // moon-sighting adjustment in days (-2 .. 2)
    bool show_gregorian = true;     // small Gregorian day numbers + conversion line
    int week_start = 7;             // ISO weekday: 1 = Monday ... 7 = Sunday

private:
    Config();
    void load(const std::string& file);
    void apply(const std::string& key, const std::string& value);
};

#endif
