#ifndef UI_INSTALLED_H
#define UI_INSTALLED_H

#include "app_state.h"

GtkWidget *ui_installed_build_page(AppState *s);
void ui_installed_refresh(AppState *s);
void ui_installed_add_row_actions(AppState *s, GtkWidget *row, const char *pkg);

#endif
