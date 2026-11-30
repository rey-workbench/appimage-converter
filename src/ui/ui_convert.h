#ifndef UI_CONVERT_H
#define UI_CONVERT_H

#include "app_state.h"

GtkWidget *ui_convert_build_page(AppState *s);
void ui_convert_set_appimage(AppState *s, const char *path);
void ui_convert_set_log(AppState *s, const char *log_text);

#endif
