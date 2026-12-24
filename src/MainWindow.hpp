#ifndef MAINWINDOW_HPP
#define MAINWINDOW_HPP

#include <gtk/gtk.h>

#include "Calendar.hpp"
#include "Hijri.hpp"
#include "Timezones.hpp"

class MainWindow {
public:
    explicit MainWindow(const hijri::Names& names);
    ~MainWindow();

    GtkWindow* window() const { return GTK_WINDOW(window_); }

    void updateTime();
    void close();
    void nextMonth();
    void prevMonth();

private:
    bool handleKey(GdkEventKey* event);

    static gboolean onKeyPress(GtkWidget*, GdkEventKey* event, gpointer self);
    static gboolean onLeave(GtkWidget* widget, GdkEventCrossing* event, gpointer);
    static gboolean onMapApplyOffset(GtkWidget* widget, GdkEvent*, gpointer);

    GtkWidget* window_ = nullptr;
    Calendar* calendar_ = nullptr;
    Timezones* timezones_ = nullptr;
};

#endif
