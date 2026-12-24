// Hijri month view. GtkCalendar only knows the Gregorian calendar, so this is
// a small custom widget (header + weekday row + 6x7 grid + footer) built from
// plain GTK3 widgets. All date maths goes through Hijri.hpp.
#ifndef CALENDAR_HPP
#define CALENDAR_HPP

#include <gtk/gtk.h>

#include "Hijri.hpp"

class Calendar {
public:
    explicit Calendar(const hijri::Names& names);

    GtkWidget* widget() const { return root_; }

    void nextYear();
    void prevYear();
    void nextMonth();
    void prevMonth();
    void goToday();
    void goLeft();
    void goRight();
    void goUp();
    void goDown();

    // Runs `external_viewer` for the selected day. False if none configured.
    bool runExternalViewer();

private:
    struct Cell {
        Calendar* self = nullptr;
        int index = 0;
        GtkWidget* button = nullptr;
        GtkWidget* label = nullptr;
        bool valid = false;        // false for days outside the supported range
        hijri::Date hijri;
        hijri::Date gregorian;
    };

    void build();
    void reserveTitleWidth();
    void reserveFooterHeight();
    void refresh();
    bool shiftDays(int days);
    bool shiftMonths(int months);
    void cellClicked(int index);

    static void onCellClicked(GtkWidget*, gpointer data);
    static gboolean onCellPress(GtkWidget*, GdkEventButton* event, gpointer data);

    hijri::Names names_;
    hijri::Date selected_;
    hijri::Date today_;

    Cell cells_[42];
    GtkWidget* root_ = nullptr;
    GtkWidget* title_ = nullptr;
    GtkWidget* subtitle_ = nullptr;
    GtkWidget* footer_ = nullptr;
    GtkWidget* week_labels_[6] = {nullptr};
};

#endif
