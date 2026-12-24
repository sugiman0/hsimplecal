#include "MainWindow.hpp"

#include <gdk/gdkkeysyms.h>

#include "Config.hpp"
#include "Style.hpp"

MainWindow::MainWindow(const hijri::Names& names) {
    const Config& cfg = Config::get();

    window_ = gtk_window_new(GTK_WINDOW_TOPLEVEL);
    g_signal_connect(window_, "destroy", G_CALLBACK(gtk_widget_destroyed), &window_);
    g_signal_connect(window_, "destroy", G_CALLBACK(gtk_main_quit), nullptr);

    gtk_widget_set_name(window_, "hsimplecal");
    gtk_window_set_title(GTK_WINDOW(window_), "hsimplecal");
    gtk_window_set_decorated(GTK_WINDOW(window_), cfg.mainwindow_decorated);
    gtk_window_set_position(GTK_WINDOW(window_), cfg.mainwindow_position);
    gtk_window_set_resizable(GTK_WINDOW(window_), cfg.mainwindow_resizable);
    gtk_window_set_keep_above(GTK_WINDOW(window_), cfg.mainwindow_keep_above);
    gtk_window_set_skip_taskbar_hint(GTK_WINDOW(window_), cfg.mainwindow_skip_taskbar);
    if (cfg.mainwindow_sticky) gtk_window_stick(GTK_WINDOW(window_));

    // Position offsets can only be applied once the window manager (or GTK's
    // "place at mouse" logic) has chosen a position, i.e. after the first map.
    if (cfg.mainwindow_xoffset != 0 || cfg.mainwindow_yoffset != 0) {
        g_signal_connect_after(window_, "map-event", G_CALLBACK(onMapApplyOffset), nullptr);
    }

    GtkWidget* root = gtk_box_new(GTK_ORIENTATION_VERTICAL, 10);
    installStyle(root);
    GtkStyleContext* ctx = gtk_widget_get_style_context(root);
    gtk_style_context_add_class(ctx, "hc-root");
    if (!cfg.mainwindow_decorated) gtk_style_context_add_class(ctx, "hc-frame");

    if (cfg.show_calendar) {
        calendar_ = new Calendar(names);
        gtk_box_pack_start(GTK_BOX(root), calendar_->widget(), FALSE, FALSE, 0);
    }
    if (cfg.show_timezones) {
        timezones_ = new Timezones();
        gtk_box_pack_start(GTK_BOX(root), timezones_->widget(), FALSE, FALSE, 0);
    }

    gtk_container_add(GTK_CONTAINER(window_), root);
    g_signal_connect(window_, "key-press-event", G_CALLBACK(onKeyPress), this);

    if (cfg.close_on_unfocus) {
        g_signal_connect(window_, "focus-out-event", G_CALLBACK(gtk_widget_destroy), window_);
    }
    if (cfg.close_on_mouseleave) {
        gtk_widget_add_events(window_, GDK_LEAVE_NOTIFY_MASK);
        g_signal_connect(window_, "leave-notify-event", G_CALLBACK(onLeave), nullptr);
    }

    gtk_widget_show_all(window_);
}

MainWindow::~MainWindow() {
    if (window_) {
        // SIGTERM path: the main loop already ended, so don't quit it again.
        g_signal_handlers_disconnect_by_func(window_, reinterpret_cast<gpointer>(gtk_main_quit), nullptr);
        gtk_widget_destroy(window_);
    }
    delete calendar_;
    delete timezones_;
}

void MainWindow::updateTime() {
    if (timezones_) timezones_->updateTime();
}

void MainWindow::close() {
    if (window_) gtk_widget_destroy(window_);
}

void MainWindow::nextMonth() {
    if (calendar_) calendar_->nextMonth();
}

void MainWindow::prevMonth() {
    if (calendar_) calendar_->prevMonth();
}

// Same shortcuts as gsimplecal, plus arrow keys and Page Up/Down.
bool MainWindow::handleKey(GdkEventKey* event) {
    const bool ctrl = event->state & GDK_CONTROL_MASK;
    const bool shift = event->state & GDK_SHIFT_MASK;
    const guint key = gdk_keyval_to_lower(event->keyval);

    if (key == GDK_KEY_Escape || (ctrl && (key == GDK_KEY_q || key == GDK_KEY_w))) {
        close();
        return true;
    }
    if (!calendar_ || ctrl) return false;

    switch (key) {
        case GDK_KEY_Return:
        case GDK_KEY_KP_Enter: calendar_->runExternalViewer(); return true;
        case GDK_KEY_n:        shift ? calendar_->nextYear() : calendar_->nextMonth(); return true;
        case GDK_KEY_p:        shift ? calendar_->prevYear() : calendar_->prevMonth(); return true;
        case GDK_KEY_Page_Down: shift ? calendar_->nextYear() : calendar_->nextMonth(); return true;
        case GDK_KEY_Page_Up:   shift ? calendar_->prevYear() : calendar_->prevMonth(); return true;
        case GDK_KEY_h:
        case GDK_KEY_Left:     calendar_->goLeft(); return true;
        case GDK_KEY_j:
        case GDK_KEY_Down:     calendar_->goDown(); return true;
        case GDK_KEY_k:
        case GDK_KEY_Up:       calendar_->goUp(); return true;
        case GDK_KEY_l:
        case GDK_KEY_Right:    calendar_->goRight(); return true;
        case GDK_KEY_g:
        case GDK_KEY_Home:     calendar_->goToday(); return true;
        default:               return false;
    }
}

gboolean MainWindow::onKeyPress(GtkWidget*, GdkEventKey* event, gpointer self) {
    return static_cast<MainWindow*>(self)->handleKey(event);
}

gboolean MainWindow::onLeave(GtkWidget* widget, GdkEventCrossing* event, gpointer) {
    if (event->detail == GDK_NOTIFY_INFERIOR) return FALSE;  // moved onto a child widget
    GtkAllocation a;
    gtk_widget_get_allocation(widget, &a);
    if (event->x <= 0 || event->y <= 0 || event->x >= a.width || event->y >= a.height) {
        gtk_widget_destroy(widget);
    }
    return FALSE;
}

gboolean MainWindow::onMapApplyOffset(GtkWidget* widget, GdkEvent*, gpointer) {
    const Config& cfg = Config::get();
    gint x = 0, y = 0;
    gtk_window_get_position(GTK_WINDOW(widget), &x, &y);
    gtk_window_move(GTK_WINDOW(widget), x + cfg.mainwindow_xoffset, y + cfg.mainwindow_yoffset);
    g_signal_handlers_disconnect_by_func(widget, reinterpret_cast<gpointer>(onMapApplyOffset), nullptr);
    return FALSE;
}
