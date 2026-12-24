// Optional world-clock rows (show_timezones / clock_label / clock_tz),
// identical in behaviour to gsimplecal.
#ifndef TIMEZONES_HPP
#define TIMEZONES_HPP

#include <string>
#include <vector>

#include <gtk/gtk.h>

class Timezones {
public:
    Timezones();

    GtkWidget* widget() const { return box_; }
    void updateTime();

private:
    struct Row {
        std::string timezone;
        GtkWidget* time_label;
    };

    GtkWidget* box_;
    std::vector<Row> rows_;
};

#endif
