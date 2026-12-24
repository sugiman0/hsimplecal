#include "Style.hpp"

#include <string>

namespace {

std::string themeColor(GtkStyleContext* ctx, const char* name, const char* fallback) {
    GdkRGBA rgba;
    if (!gtk_style_context_lookup_color(ctx, name, &rgba)) gdk_rgba_parse(&rgba, fallback);
    gchar* text = gdk_rgba_to_string(&rgba);
    std::string result = text;
    g_free(text);
    return result;
}

}  // namespace

void installStyle(GtkWidget* reference_widget) {
    static bool installed = false;
    if (installed) return;
    installed = true;

    GtkStyleContext* ctx = gtk_widget_get_style_context(reference_widget);
    const std::string accent = themeColor(ctx, "theme_selected_bg_color", "#3584e4");
    const std::string accent_fg = themeColor(ctx, "theme_selected_fg_color", "#ffffff");
    const std::string border = themeColor(ctx, "borders", "#9a9996");
    const std::string text = themeColor(ctx, "theme_fg_color", "#2e3436");

    gchar* css = g_strdup_printf(
        ".hc-root { padding: 8px; }\n"
        ".hc-frame { border: 1px solid %s; }\n"
        ".hc-nav { padding: 2px 6px; min-width: 0; min-height: 0; }\n"
        ".hc-dayname { opacity: 0.65; font-weight: bold; }\n"
        ".hc-weeknum { opacity: 0.6; }\n"
        ".hc-weeksep { min-width: 1px; background-color: alpha(%s, 0.3); }\n"  // visible on light and dark
        ".hc-dim { opacity: 0.65; }\n"
        ".hc-cell { padding: 2px 0; min-width: 0; min-height: 0;"
        "  border: 1px solid transparent; border-radius: 4px;"
        "  background-image: none; background-color: transparent; box-shadow: none; }\n"
        ".hc-cell:hover { background-color: alpha(%s, 0.25); }\n"
        ".hc-cell.hc-other { opacity: 0.45; }\n"
        ".hc-cell.hc-today { border-color: %s; font-weight: bold; }\n"
        ".hc-cell.hc-selected, .hc-cell.hc-selected:hover"
        "  { background-color: %s; color: %s; }\n",
        border.c_str(), text.c_str(), accent.c_str(), accent.c_str(), accent.c_str(), accent_fg.c_str());

    GtkCssProvider* provider = gtk_css_provider_new();
    GError* error = nullptr;
    if (!gtk_css_provider_load_from_data(provider, css, -1, &error)) {
        g_warning("hsimplecal: CSS error: %s", error->message);
        g_error_free(error);
    }
    gtk_style_context_add_provider_for_screen(gdk_screen_get_default(),
                                              GTK_STYLE_PROVIDER(provider),
                                              GTK_STYLE_PROVIDER_PRIORITY_APPLICATION);
    g_object_unref(provider);
    g_free(css);
}
