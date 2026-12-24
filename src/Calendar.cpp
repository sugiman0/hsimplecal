#include "Calendar.hpp"

#include <algorithm>
#include <cstdio>
#include <ctime>
#include <string>
#include <vector>

#include "Config.hpp"
#include "Digits.hpp"

namespace {

GDate* newGDate(const hijri::Date& d) {
    return g_date_new_dmy(static_cast<GDateDay>(d.day), static_cast<GDateMonth>(d.month),
                          static_cast<GDateYear>(d.year));
}

hijri::Date fromGDate(const GDate* g) {
    return {g_date_get_year(g), static_cast<int>(g_date_get_month(g)), g_date_get_day(g)};
}

void setClass(GtkWidget* widget, const char* name, bool on) {
    GtkStyleContext* ctx = gtk_widget_get_style_context(widget);
    if (on) gtk_style_context_add_class(ctx, name);
    else gtk_style_context_remove_class(ctx, name);
}

void addClass(GtkWidget* widget, const char* name) { setClass(widget, name, true); }

void replaceAll(std::string& s, const std::string& from, const std::string& to) {
    for (size_t pos = 0; (pos = s.find(from, pos)) != std::string::npos; pos += to.size()) {
        s.replace(pos, from.size(), to);
    }
}

std::string formatInt(const char* fmt, int value) {
    char buf[32];
    std::snprintf(buf, sizeof(buf), fmt, value);
    return buf;
}

using digits::number;

bool isArabic() { return Config::get().hijri_lang == "ar"; }

// The era label after a Hijri year ("AH", "هـ") is only shown when both
// calendars are shown, to tell them apart. With show_gregorian = 0 everything on
// screen is Hijri and the label is dropped.
std::string era(const std::string& notation) {
    return Config::get().show_gregorian ? " " + notation : "";
}

// Separator between the weekday name and the date in the footer.
const char* weekdaySeparator() { return isArabic() ? "، " : ", "; }

// Column headers. The data only has full weekday names, so compact ones
// are chosen by ISO weekday (1 = Monday ... 7 = Sunday).
std::string shortWeekday(const std::string& lang, int iso_weekday, const std::string& full) {
    if (lang == "ar") {  // the usual one-letter Arabic abbreviations
        static const char* const ar[] = {"ن", "ث", "ر", "خ", "ج", "س", "ح"};  // Mon .. Sun
        return ar[iso_weekday - 1];
    }
    if (lang == "tr") {
        static const char* const tr[] = {"Pzt", "Sal", "Çar", "Per", "Cum", "Cmt", "Paz"};
        return tr[iso_weekday - 1];
    }
    if (lang == "bn") {
        static const char* const bn[] = {"সোম", "মঙ্গল", "বুধ", "বৃহ", "শুক্র", "শনি", "রবি"};
        return bn[iso_weekday - 1];
    }
    const gchar* end = g_utf8_offset_to_pointer(full.c_str(), 3);  // "Mon", "Tue", ...
    return full.substr(0, end - full.c_str());
}

template <void (Calendar::*Fn)()>
void trampoline(GtkWidget*, gpointer self) {
    (static_cast<Calendar*>(self)->*Fn)();
}

}  // namespace

Calendar::Calendar(const hijri::Names& names) : names_(names) {
    hijri::Date today_gregorian;
    hijri::today(&today_, &today_gregorian);
    selected_ = today_;
    build();
    refresh();
}

void Calendar::build() {
    const Config& cfg = Config::get();

    root_ = gtk_box_new(GTK_ORIENTATION_VERTICAL, 4);

    // --- header: « ‹  Month Year  › » ---------------------------------------
    // The navigation arrows look and sit the same in every layout: « ‹ on the left,
    // › » on the right. They are pinned to left-to-right, so a right-to-left locale
    // (force_lang = ar_SA.UTF-8) neither swaps their positions nor flips the glyphs
    // (Unicode mirrors « ‹ › » inside right-to-left text).
    GtkWidget* header = gtk_box_new(GTK_ORIENTATION_HORIZONTAL, 0);
    gtk_widget_set_direction(header, GTK_TEXT_DIR_LTR);
    auto navButton = [&](const char* glyph, GCallback cb) {
        GtkWidget* b = gtk_button_new_with_label(glyph);
        gtk_widget_set_direction(b, GTK_TEXT_DIR_LTR);
        gtk_widget_set_direction(gtk_bin_get_child(GTK_BIN(b)), GTK_TEXT_DIR_LTR);  // the label
        gtk_button_set_relief(GTK_BUTTON(b), GTK_RELIEF_NONE);
        gtk_widget_set_can_focus(b, FALSE);
        addClass(b, "hc-nav");
        g_signal_connect(b, "clicked", cb, this);
        return b;
    };
    // What they do follows the reading direction. Left-to-right: the left buttons go
    // back in time, the right ones forward. Right-to-left: time runs from right to
    // left, so the right buttons go back and the left ones forward.
    const bool rtl = gtk_widget_get_default_direction() == GTK_TEXT_DIR_RTL;
    const GCallback year_back = G_CALLBACK(trampoline<&Calendar::prevYear>);
    const GCallback year_forward = G_CALLBACK(trampoline<&Calendar::nextYear>);
    const GCallback month_back = G_CALLBACK(trampoline<&Calendar::prevMonth>);
    const GCallback month_forward = G_CALLBACK(trampoline<&Calendar::nextMonth>);
    GtkWidget* left_year = navButton("«", rtl ? year_forward : year_back);
    GtkWidget* left_month = navButton("‹", rtl ? month_forward : month_back);
    GtkWidget* right_month = navButton("›", rtl ? month_back : month_forward);
    GtkWidget* right_year = navButton("»", rtl ? year_back : year_forward);
    title_ = gtk_label_new(nullptr);
    reserveTitleWidth();
    gtk_box_pack_start(GTK_BOX(header), left_year, FALSE, FALSE, 0);
    gtk_box_pack_start(GTK_BOX(header), left_month, FALSE, FALSE, 0);
    gtk_box_pack_start(GTK_BOX(header), title_, TRUE, TRUE, 0);
    gtk_box_pack_end(GTK_BOX(header), right_year, FALSE, FALSE, 0);
    gtk_box_pack_end(GTK_BOX(header), right_month, FALSE, FALSE, 0);
    gtk_box_pack_start(GTK_BOX(root_), header, FALSE, FALSE, 0);

    subtitle_ = gtk_label_new(nullptr);
    addClass(subtitle_, "hc-dim");
    if (cfg.show_gregorian) gtk_box_pack_start(GTK_BOX(root_), subtitle_, FALSE, FALSE, 0);

    // --- grid: weekday names + 6 weeks ---------------------------------------
    // Without week numbers all seven columns are equally wide. With them the grid
    // has two narrow columns first (number, divider), so the seven day columns are
    // kept equal with a size group instead.
    const bool weeks = cfg.show_week_numbers;
    const int col0 = weeks ? 2 : 0;  // grid column of the first weekday
    GtkSizeGroup* day_width = weeks ? gtk_size_group_new(GTK_SIZE_GROUP_HORIZONTAL) : nullptr;
    auto addDayColumnWidget = [&](GtkWidget* widget) {
        if (!weeks) return;
        gtk_size_group_add_widget(day_width, widget);
        gtk_widget_set_hexpand(widget, TRUE);
    };

    GtkWidget* grid = gtk_grid_new();
    gtk_grid_set_column_homogeneous(GTK_GRID(grid), !weeks);
    gtk_grid_set_row_spacing(GTK_GRID(grid), 1);
    gtk_grid_set_column_spacing(GTK_GRID(grid), 1);
    gtk_widget_set_margin_top(grid, 4);
    gtk_box_pack_start(GTK_BOX(root_), grid, FALSE, FALSE, 0);

    for (int c = 0; c < 7; ++c) {
        const int iso = (cfg.week_start - 1 + c) % 7 + 1;
        const std::string text = shortWeekday(cfg.hijri_lang, iso, names_.weekdays[iso - 1]);
        GtkWidget* label = gtk_label_new(text.c_str());
        addClass(label, "hc-dayname");
        addDayColumnWidget(label);
        gtk_grid_attach(GTK_GRID(grid), label, col0 + c, 0, 1, 1);
    }

    if (weeks) {
        // Divider between the week numbers and the dates (mirrors with the layout).
        GtkWidget* divider = gtk_separator_new(GTK_ORIENTATION_VERTICAL);
        addClass(divider, "hc-weeksep");
        gtk_widget_set_margin_start(divider, 3);
        gtk_widget_set_margin_end(divider, 3);
        gtk_grid_attach(GTK_GRID(grid), divider, 1, 1, 1, 6);  // beside the six week rows
    }

    for (int r = 0; r < 6; ++r) {
        if (weeks) {
            week_labels_[r] = gtk_label_new(nullptr);
            gtk_label_set_width_chars(GTK_LABEL(week_labels_[r]), 2);  // same width for 9 and 10
            addClass(week_labels_[r], "hc-weeknum");
            gtk_grid_attach(GTK_GRID(grid), week_labels_[r], 0, r + 1, 1, 1);
        }
        for (int c = 0; c < 7; ++c) {
            Cell& cell = cells_[r * 7 + c];
            cell.self = this;
            cell.index = r * 7 + c;
            cell.button = gtk_button_new();
            cell.label = gtk_label_new(nullptr);
            gtk_label_set_justify(GTK_LABEL(cell.label), GTK_JUSTIFY_CENTER);
            gtk_container_add(GTK_CONTAINER(cell.button), cell.label);
            gtk_button_set_relief(GTK_BUTTON(cell.button), GTK_RELIEF_NONE);
            gtk_widget_set_can_focus(cell.button, FALSE);
            gtk_widget_set_size_request(cell.button, 38, cfg.show_gregorian ? 42 : 30);
            addClass(cell.button, "hc-cell");
            addDayColumnWidget(cell.button);
            g_signal_connect(cell.button, "clicked", G_CALLBACK(onCellClicked), &cell);
            g_signal_connect(cell.button, "button-press-event", G_CALLBACK(onCellPress), &cell);
            gtk_grid_attach(GTK_GRID(grid), cell.button, col0 + c, r + 1, 1, 1);
        }
    }
    if (day_width) g_object_unref(day_width);  // the widgets keep it alive

    // --- footer: selected date in both calendars -------------------------------
    footer_ = gtk_label_new(nullptr);
    gtk_label_set_justify(GTK_LABEL(footer_), GTK_JUSTIFY_CENTER);
    gtk_label_set_line_wrap(GTK_LABEL(footer_), TRUE);   // wraps to the grid's width
    gtk_label_set_max_width_chars(GTK_LABEL(footer_), 1);  // ...and never widens the window
    gtk_widget_set_margin_top(footer_, 6);
    gtk_box_pack_start(GTK_BOX(root_), footer_, FALSE, FALSE, 0);

    gtk_widget_show_all(root_);
    reserveFooterHeight();
}

// The footer wraps when its first line is wider than the calendar, e.g.
// "Wednesday, 11 Jumada al-Akhirah 1448 AH". Lay out the worst case up front and
// reserve that height, so the window does not change height while browsing.
void Calendar::reserveFooterHeight() {
    const Config& cfg = Config::get();
    int calendar_width = 0;
    gtk_widget_get_preferred_width(root_, nullptr, &calendar_width);

    PangoLayout* layout = gtk_widget_create_pango_layout(footer_, nullptr);

    auto widest = [&](const std::string* items, int count) {
        std::string best;
        int best_width = -1;
        for (int i = 0; i < count; ++i) {
            gchar* markup = g_markup_printf_escaped("<b>%s</b>", items[i].c_str());
            pango_layout_set_markup(layout, markup, -1);
            g_free(markup);
            int width = 0, height = 0;
            pango_layout_get_pixel_size(layout, &width, &height);
            if (width > best_width) {
                best_width = width;
                best = items[i];
            }
        }
        return best;
    };

    const std::string weekday = widest(names_.weekdays, 7);
    const std::string month = widest(names_.hijri_months, 12);
    gchar* text = g_markup_printf_escaped("<b>%s%s%s %s %s%s</b>", weekday.c_str(), weekdaySeparator(),
                                          number(88).c_str(), month.c_str(), number(8888).c_str(),
                                          era(names_.hijri_notation).c_str());
    if (cfg.show_gregorian) {
        gchar* line2 = g_markup_printf_escaped("%s %s %s %s", number(28).c_str(),
                                               widest(names_.gregorian_months, 12).c_str(),
                                               number(8888).c_str(), names_.gregorian_notation.c_str());
        gchar* both = g_strdup_printf("%s\n%s", text, line2);
        g_free(text);
        g_free(line2);
        text = both;
    }
    pango_layout_set_markup(layout, text, -1);
    g_free(text);
    pango_layout_set_wrap(layout, PANGO_WRAP_WORD);
    pango_layout_set_width(layout, calendar_width * PANGO_SCALE);
    int width = 0, height = 0;
    pango_layout_get_pixel_size(layout, &width, &height);
    g_object_unref(layout);

    gtk_widget_set_size_request(footer_, -1, height);
    gtk_label_set_yalign(GTK_LABEL(footer_), 0.0f);  // spare room goes below the text
}

// The longest month title decides the header width. Measure all twelve with
// the current font and reserve that much, so the window keeps the same size
// while browsing instead of jumping between "Rajab" and "Jumada al-Akhirah".
void Calendar::reserveTitleWidth() {
    int widest = 0;
    for (int m = 0; m < 12; ++m) {
        gchar* markup = g_markup_printf_escaped("<b>%s %s%s</b>", names_.hijri_months[m].c_str(),
                                                number(8888).c_str(),
                                                era(names_.hijri_notation).c_str());
        PangoLayout* layout = gtk_widget_create_pango_layout(title_, nullptr);
        pango_layout_set_markup(layout, markup, -1);
        int width = 0, height = 0;
        pango_layout_get_pixel_size(layout, &width, &height);
        widest = std::max(widest, width);
        g_object_unref(layout);
        g_free(markup);
    }
    gtk_widget_set_size_request(title_, widest + 8, -1);
}

void Calendar::refresh() {
    const Config& cfg = Config::get();

    hijri::MonthInfo month;
    if (!hijri::monthInfo(selected_.year, selected_.month, &month)) return;

    // Header: "Rajab 1448 AH"
    gchar* title = g_markup_printf_escaped("<b>%s %s%s</b>",
                                           names_.hijri_months[selected_.month - 1].c_str(),
                                           number(selected_.year).c_str(),
                                           era(names_.hijri_notation).c_str());
    gtk_label_set_markup(GTK_LABEL(title_), title);
    g_free(title);

    // Sub-header: Gregorian months covered, e.g. "December 2026 – January 2027"
    GDate* first = newGDate(month.first_gregorian);
    GDate* last = newGDate(month.first_gregorian);
    g_date_add_days(last, month.length - 1);
    const hijri::Date a = fromGDate(first), b = fromGDate(last);
    g_date_free(first);
    g_date_free(last);
    const std::string& ma = names_.gregorian_months[a.month - 1];
    const std::string& mb = names_.gregorian_months[b.month - 1];
    gchar* sub = a.month == b.month && a.year == b.year
                     ? g_markup_printf_escaped("<small>%s %s</small>", ma.c_str(), number(a.year).c_str())
                 : a.year == b.year
                     ? g_markup_printf_escaped("<small>%s \xE2\x80\x93 %s %s</small>", ma.c_str(), mb.c_str(), number(a.year).c_str())
                     : g_markup_printf_escaped("<small>%s %s \xE2\x80\x93 %s %s</small>", ma.c_str(), number(a.year).c_str(), mb.c_str(), number(b.year).c_str());
    gtk_label_set_markup(GTK_LABEL(subtitle_), sub);
    g_free(sub);

    // Day cells. Always 6 rows, like GtkCalendar; days of the neighbouring
    // Hijri months fill the gaps (dimmed) unless there is no data there.
    const int lead = (month.first_weekday - cfg.week_start + 7) % 7;

    int prev_year = selected_.year, prev_month = selected_.month - 1;
    if (prev_month < 1) { prev_month = 12; --prev_year; }
    int next_year = selected_.year, next_month = selected_.month + 1;
    if (next_month > 12) { next_month = 1; ++next_year; }
    hijri::MonthInfo prev, next;
    const int prev_length = hijri::monthInfo(prev_year, prev_month, &prev) ? prev.length : 0;
    const bool has_next = hijri::monthInfo(next_year, next_month, &next);

    GDate* g = newGDate(month.first_gregorian);
    g_date_subtract_days(g, lead);

    for (int i = 0; i < 42; ++i, g_date_add_days(g, 1)) {
        Cell& cell = cells_[i];
        bool other = false;

        if (i < lead) {
            other = true;
            cell.hijri = prev_length > 0 ? hijri::Date{prev_year, prev_month, prev_length - lead + i + 1}
                                         : hijri::Date{};
        } else if (i < lead + month.length) {
            cell.hijri = {selected_.year, selected_.month, i - lead + 1};
        } else {
            other = true;
            cell.hijri = has_next ? hijri::Date{next_year, next_month, i - lead - month.length + 1}
                                  : hijri::Date{};
        }
        cell.valid = cell.hijri.year != 0;
        cell.gregorian = fromGDate(g);

        if (!cell.valid) {
            gtk_label_set_text(GTK_LABEL(cell.label), "");
        } else if (cfg.show_gregorian) {
            gchar* text = g_strdup_printf("%s\n<span size='small' alpha='65%%'>%s</span>",
                                          number(cell.hijri.day).c_str(),
                                          number(cell.gregorian.day).c_str());
            gtk_label_set_markup(GTK_LABEL(cell.label), text);
            g_free(text);
        } else {
            gchar* text = g_strdup(number(cell.hijri.day).c_str());
            gtk_label_set_text(GTK_LABEL(cell.label), text);
            g_free(text);
        }

        gtk_widget_set_sensitive(cell.button, cell.valid);
        setClass(cell.button, "hc-other", other);
        setClass(cell.button, "hc-today", cfg.mark_today && cell.valid && cell.hijri == today_);
        setClass(cell.button, "hc-selected", cell.valid && cell.hijri == selected_);
    }
    g_date_free(g);

    // Week numbers: week of the Hijri year (week 1 contains 1 Muharram).
    if (cfg.show_week_numbers) {
        for (int r = 0; r < 6; ++r) {
            std::string text;  // stays empty for a row entirely outside the supported range
            for (int c = 0; c < 7 && text.empty(); ++c) {
                const Cell& cell = cells_[r * 7 + c];
                int week = 0;
                if (cell.valid && hijri::weekNumber(cell.hijri, cfg.week_start, &week)) {
                    text = "<small>" + number(week) + "</small>";
                }
            }
            gtk_label_set_markup(GTK_LABEL(week_labels_[r]), text.c_str());
        }
    }

    // Footer: "Saturday, 10 Rajab 1448 AH" / "19 December 2026 CE"
    hijri::Date sel_gregorian;
    if (hijri::toGregorian(selected_, &sel_gregorian)) {
        GDate* sg = newGDate(sel_gregorian);
        const int weekday = g_date_get_weekday(sg);  // 1 = Monday ... 7 = Sunday
        g_date_free(sg);
        gchar* line1 = g_markup_printf_escaped("<b>%s%s%s %s %s%s</b>",
                                               names_.weekdays[weekday - 1].c_str(), weekdaySeparator(),
                                               number(selected_.day).c_str(),
                                               names_.hijri_months[selected_.month - 1].c_str(),
                                               number(selected_.year).c_str(),
                                               era(names_.hijri_notation).c_str());
        gchar* text = line1;
        if (cfg.show_gregorian) {
            gchar* line2 = g_markup_printf_escaped("%s %s %s %s", number(sel_gregorian.day).c_str(),
                                                   names_.gregorian_months[sel_gregorian.month - 1].c_str(),
                                                   number(sel_gregorian.year).c_str(),
                                                   names_.gregorian_notation.c_str());
            text = g_strdup_printf("%s\n%s", line1, line2);
            g_free(line1);
            g_free(line2);
        }
        gtk_label_set_markup(GTK_LABEL(footer_), text);
        g_free(text);
    }
}

// --- navigation -----------------------------------------------------------

bool Calendar::shiftDays(int days) {
    hijri::Date g;
    if (!hijri::toGregorian(selected_, &g)) return false;
    GDate* gd = newGDate(g);
    if (days >= 0) g_date_add_days(gd, days);
    else g_date_subtract_days(gd, -days);
    const hijri::Date moved = fromGDate(gd);
    g_date_free(gd);

    hijri::Date h;
    if (!hijri::toHijri(moved, &h)) return false;  // outside the supported range
    selected_ = h;
    refresh();
    return true;
}

bool Calendar::shiftMonths(int months) {
    const int index = selected_.year * 12 + (selected_.month - 1) + months;
    const int year = index / 12;
    const int month = index % 12 + 1;
    hijri::MonthInfo info;
    if (!hijri::monthInfo(year, month, &info)) return false;  // outside the supported range
    selected_ = {year, month, std::min(selected_.day, info.length)};
    refresh();
    return true;
}

void Calendar::nextYear() { shiftMonths(12); }
void Calendar::prevYear() { shiftMonths(-12); }
void Calendar::nextMonth() { shiftMonths(1); }
void Calendar::prevMonth() { shiftMonths(-1); }
void Calendar::goLeft() { shiftDays(-1); }
void Calendar::goRight() { shiftDays(1); }
void Calendar::goUp() { shiftDays(-7); }
void Calendar::goDown() { shiftDays(7); }

void Calendar::goToday() {
    selected_ = today_;
    refresh();
}

// --- mouse ------------------------------------------------------------------

void Calendar::cellClicked(int index) {
    const Cell& cell = cells_[index];
    if (!cell.valid) return;
    selected_ = cell.hijri;
    refresh();
}

void Calendar::onCellClicked(GtkWidget*, gpointer data) {
    Cell* cell = static_cast<Cell*>(data);
    cell->self->cellClicked(cell->index);
}

gboolean Calendar::onCellPress(GtkWidget*, GdkEventButton* event, gpointer data) {
    if (event->type == GDK_2BUTTON_PRESS && event->button == 1) {
        Cell* cell = static_cast<Cell*>(data);
        cell->self->cellClicked(cell->index);
        cell->self->runExternalViewer();
    }
    return FALSE;
}

// --- external viewer ----------------------------------------------------------

// The command is run through /bin/sh after substitution. It is passed through
// strftime() with the *Gregorian* date of the selected day (so existing
// gsimplecal viewers keep working), and these Hijri placeholders are
// replaced first: {hy} = year, {hm} = month (2 digits), {hd} = day (2 digits).
bool Calendar::runExternalViewer() {
    std::string command = Config::get().external_viewer;
    if (command.empty()) return false;

    hijri::Date g;
    if (!hijri::toGregorian(selected_, &g)) return false;

    replaceAll(command, "{hy}", formatInt("%04d", selected_.year));
    replaceAll(command, "{hm}", formatInt("%02d", selected_.month));
    replaceAll(command, "{hd}", formatInt("%02d", selected_.day));

    GDate* gd = newGDate(g);
    struct tm tm_buf = {};
    tm_buf.tm_mday = g.day;
    tm_buf.tm_mon = g.month - 1;
    tm_buf.tm_year = g.year - 1900;
    tm_buf.tm_wday = g_date_get_weekday(gd) % 7;  // tm: Sunday = 0
    tm_buf.tm_yday = g_date_get_day_of_year(gd) - 1;
    g_date_free(gd);

    std::vector<char> buffer(command.size() * 4 + 256);
    if (strftime(buffer.data(), buffer.size(), command.c_str(), &tm_buf) == 0) return false;

    gchar* argv[] = {const_cast<gchar*>("/bin/sh"), const_cast<gchar*>("-c"), buffer.data(), nullptr};
    GError* error = nullptr;
    if (!g_spawn_async(nullptr, argv, nullptr, static_cast<GSpawnFlags>(0), nullptr, nullptr,
                       nullptr, &error)) {
        g_warning("hsimplecal: cannot run external_viewer: %s", error->message);
        g_error_free(error);
        return false;
    }
    return true;
}
