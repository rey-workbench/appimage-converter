#ifndef UI_H
#define UI_H

#include <adwaita.h>

void ui_activate(GtkApplication *app, gpointer user_data);
void ui_open(GApplication *app, GFile **files, gint n_files, const gchar *hint, gpointer user_data);

#endif
