#ifndef UI_CONVERT_H
#define UI_CONVERT_H

#include "app_state.h"

GtkWidget *ui_convert_build_page(AppState *s);
void ui_convert_set_appimage(AppState *s, const char *path);
void ui_convert_set_batch(AppState *s, GPtrArray *paths);
void ui_convert_set_log(AppState *s, const char *log_text);
void ui_convert_update_hint(AppState *s, const char *pkg, const char *new_ver);
void ui_convert_inspect_start(AppState *s, const char *path);
gboolean ui_convert_on_drop(GtkDropTarget *t, const GValue *val, double x, double y, gpointer data);
void ui_convert_on_pick_file(GtkButton *btn, gpointer data);
void ui_convert_on_pick_outdir(GtkButton *btn, gpointer data);
void ui_convert_on_run(GtkButton *btn, gpointer data);

#endif
