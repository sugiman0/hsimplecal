// hsimplecal - lightweight Hijri calendar applet (GTK3).
//
// Behaves like gsimplecal: run it to show the calendar, run it again to close
// it. `next_month` / `prev_month` change the month of a running instance.
#include <csignal>
#include <cstdio>
#include <cstdlib>
#include <cstring>
#include <iostream>
#include <string>
#include <vector>

#include <glib-unix.h>
#include <gtk/gtk.h>

#include "Config.hpp"
#include "Hijri.hpp"
#include "MainWindow.hpp"
#include "Unique.hpp"

namespace {

const char kName[] = "hsimplecal";
const char kVersion[] = "1.3";

MainWindow* g_window = nullptr;

gboolean onTerminate(gpointer) { gtk_main_quit(); return G_SOURCE_REMOVE; }
gboolean onNextMonth(gpointer) { if (g_window) g_window->nextMonth(); return G_SOURCE_CONTINUE; }
gboolean onPrevMonth(gpointer) { if (g_window) g_window->prevMonth(); return G_SOURCE_CONTINUE; }
gboolean onTick(gpointer) { if (g_window) g_window->updateTime(); return G_SOURCE_CONTINUE; }

void usage(const char* program) {
    std::cerr << "usage: " << program << " [options] [commands]\n"
              << "\noptions:\n"
              << "\t-h, --help\n\t\tprint this help text and quit\n"
              << "\t-v, --version\n\t\tprint version info and quit\n"
              << "\ncommands:\n"
              << "\tnext_month, prev_month\n"
              << "\t\tif program is running, switch the displayed month\n"
              << "\t\totherwise simply run the program\n"
              << "\tif no command is given\n"
              << "\t\tif program is not running, start it\n"
              << "\t\totherwise stop it\n";
}

int fatal(const std::string& headline, const std::string& detail) {
    std::cerr << kName << ": " << headline << "\n" << detail << std::endl;
    GtkWidget* dialog = gtk_message_dialog_new(nullptr, GTK_DIALOG_MODAL, GTK_MESSAGE_ERROR,
                                               GTK_BUTTONS_CLOSE, "%s", headline.c_str());
    gtk_message_dialog_format_secondary_text(GTK_MESSAGE_DIALOG(dialog), "%s", detail.c_str());
    gtk_dialog_run(GTK_DIALOG(dialog));
    gtk_widget_destroy(dialog);
    return 1;
}

}  // namespace

int main(int argc, char* argv[]) {
    std::string command;
    if (argc >= 2) {
        const std::string arg = argv[1];
        if (arg == "-h" || arg == "--help") {
            usage(argv[0]);
            return 2;
        } else if (arg == "-v" || arg == "--version") {
            std::cout << kName << " " << kVersion << std::endl;
            return 0;
        } else if (arg == "next_month" || arg == "prev_month") {
            command = arg;
        } else {
            std::cerr << kName << ": unknown argument '" << arg << "'\n";
            usage(argv[0]);
            return 2;
        }
    }

    Config& config = Config::get();

    // Toggle: if an instance is already running, talk to it and leave.
    Unique unique;
    if (!unique.acquire()) {
        const int sig = command == "next_month" ? SIGUSR1
                      : command == "prev_month" ? SIGUSR2
                                                : SIGTERM;
        if (!unique.signalOwner(sig)) {
            std::cerr << kName << ": could not reach the running instance\n";
            return 1;
        }
        return 0;
    }

    if (!config.force_lang.empty()) {
        setenv("LANG", config.force_lang.c_str(), 1);  // must happen before gtk_init
    }
    if (!gtk_init_check(&argc, &argv)) {
        std::cerr << kName << ": cannot open display\n";
        return 1;
    }

    hijri::Names names;
    if (!hijri::loadNames(config.hijri_lang, &names)) {
        std::cerr << kName << ": unsupported hijri_lang '" << config.hijri_lang
                  << "' (use en, ar, bn or tr); falling back to en\n";
        hijri::loadNames("en", &names);
    }

    hijri::setDayOffset(config.hijri_offset);  // before anything converts a date

    hijri::Date today_hijri, today_gregorian;
    if (!hijri::today(&today_hijri, &today_gregorian)) {
        const hijri::Range r = hijri::supportedRange();
        char range[160];
        std::snprintf(range, sizeof(range),
                      "The Umm al-Qura data covers %04d-%02d-%02d to %04d-%02d-%02d (%d AH to %d AH).",
                      r.gregorian_min.year, r.gregorian_min.month, r.gregorian_min.day,
                      r.gregorian_max.year, r.gregorian_max.month, r.gregorian_max.day,
                      r.first_hijri_year, r.last_hijri_year);
        return fatal("Today's date is outside the supported range", range);
    }

    g_unix_signal_add(SIGTERM, onTerminate, nullptr);
    g_unix_signal_add(SIGINT, onTerminate, nullptr);
    g_unix_signal_add(SIGUSR1, onNextMonth, nullptr);
    g_unix_signal_add(SIGUSR2, onPrevMonth, nullptr);

    g_window = new MainWindow(names);

    if (config.show_timezones) {
        // Only refresh every second if seconds are displayed.
        const guint interval = config.clock_format.find("%S") != std::string::npos ? 1000 : 30 * 1000;
        g_timeout_add(interval, onTick, nullptr);
    }

    gtk_main();

    delete g_window;
    g_window = nullptr;
    return 0;
}
