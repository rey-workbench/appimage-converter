#ifndef UI_COMMON_H
#define UI_COMMON_H

#include "app_state.h"

AppState *app_state_ref(AppState *s);
void app_state_unref(AppState *s);
void ui_stop_pulse(AppState *s);
void ui_set_status_style(GtkLabel *lbl, const char *cls);
void ui_post_status(gpointer user_data, gboolean busy, const char *text, double fraction, const char *log_text);

#endif
