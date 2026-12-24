#ifndef STYLE_HPP
#define STYLE_HPP

#include <gtk/gtk.h>

// Installs the calendar's CSS once. Colours are taken from the current GTK
// theme (with fallbacks), so the calendar follows light/dark themes.
void installStyle(GtkWidget* reference_widget);

#endif
