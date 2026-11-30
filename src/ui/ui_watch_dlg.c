#include "ui_watch_dlg.h"
#include "ui_common.h"
#include "watch.h"

typedef struct { AppState *state; GtkWidget *group; GPtrArray *dirs; GPtrArray *rows; } WatchDlgCtx;

static void refresh_watch_list(WatchDlgCtx *ctx);

static gboolean is_watch_active(void) {
    char *argv[] = {"systemctl", "--user", "is-active", "--quiet", "appimage2deb-watch.service", NULL};
    int st = 1;
    return g_spawn_sync(NULL, argv, NULL, G_SPAWN_SEARCH_PATH | G_SPAWN_STDERR_TO_DEV_NULL,
                        NULL, NULL, NULL, NULL, &st, NULL) && st == 0;
}

static void on_watch_switch(GObject *obj, GParamSpec *pspec, gpointer data) {
    (void)pspec; (void)data;
    gboolean active = adw_switch_row_get_active(ADW_SWITCH_ROW(obj));
    char *dir = g_build_filename(g_get_user_config_dir(), "systemd", "user", NULL);
    g_mkdir_with_parents(dir, 0755);
    char *unit = g_build_filename(dir, "appimage2deb-watch.service", NULL);
    if (active && !g_file_test(unit, G_FILE_TEST_EXISTS)) {
        char *exe = g_file_read_link("/proc/self/exe", NULL);
        char *txt = g_strdup_printf("[Unit]\nDescription=appimage2deb AppImage Watcher\n\n[Service]\n"
            "ExecStart=%s --watch\nRestart=on-failure\n\n[Install]\nWantedBy=default.target\n",
            exe ? exe : "/usr/bin/appimage2deb");
        g_file_set_contents(unit, txt, -1, NULL);
        g_free(txt); g_free(exe);
    }
    char *argv[] = {"systemctl", "--user", active ? "enable" : "disable", "--now", "appimage2deb-watch.service", NULL};
    g_spawn_sync(NULL, argv, NULL, G_SPAWN_SEARCH_PATH | G_SPAWN_STDERR_TO_DEV_NULL, NULL, NULL, NULL, NULL, NULL, NULL);
    g_free(unit); g_free(dir);
}

static void on_rm_dir(GtkButton *btn, gpointer data) {
    WatchDlgCtx *ctx = data;
    guint idx = GPOINTER_TO_UINT(g_object_get_data(G_OBJECT(btn), "idx"));
    if (idx < ctx->dirs->len) { g_ptr_array_remove_index(ctx->dirs, idx); watch_dirs_save(ctx->dirs); refresh_watch_list(ctx); }
}

static void on_add_dir_done(GObject *src, GAsyncResult *res, gpointer data) {
    WatchDlgCtx *ctx = data;
    GFile *f = gtk_file_dialog_select_folder_finish(GTK_FILE_DIALOG(src), res, NULL);
    if (f) {
        char *p = g_file_get_path(f);
        if (p) { g_ptr_array_add(ctx->dirs, p); watch_dirs_save(ctx->dirs); refresh_watch_list(ctx); }
        g_object_unref(f);
    }
}

static void on_add_dir(GtkButton *btn, gpointer data) {
    (void)btn; WatchDlgCtx *ctx = data;
    GtkFileDialog *dlg = gtk_file_dialog_new(); gtk_file_dialog_set_title(dlg, "Add Watch Folder");
    gtk_file_dialog_select_folder(dlg, GTK_WINDOW(ctx->state->win), NULL, on_add_dir_done, ctx);
    g_object_unref(dlg);
}

static void refresh_watch_list(WatchDlgCtx *ctx) {
    for (guint i = 0; i < ctx->rows->len; i++)
        adw_preferences_group_remove(ADW_PREFERENCES_GROUP(ctx->group), g_ptr_array_index(ctx->rows, i));
    g_ptr_array_set_size(ctx->rows, 0);
    for (guint i = 0; i < ctx->dirs->len; i++) {
        GtkWidget *row = adw_action_row_new();
        adw_preferences_row_set_title(ADW_PREFERENCES_ROW(row), g_ptr_array_index(ctx->dirs, i));
        GtkWidget *rm = gtk_button_new_from_icon_name("user-trash-symbolic");
        gtk_widget_add_css_class(rm, "flat"); gtk_widget_set_valign(rm, GTK_ALIGN_CENTER);
        g_object_set_data(G_OBJECT(rm), "idx", GUINT_TO_POINTER(i));
        g_signal_connect(rm, "clicked", G_CALLBACK(on_rm_dir), ctx);
        adw_action_row_add_suffix(ADW_ACTION_ROW(row), rm);
        adw_preferences_group_add(ADW_PREFERENCES_GROUP(ctx->group), row);
        g_ptr_array_add(ctx->rows, row);
    }
}

static void on_dlg_closed(AdwDialog *dlg, gpointer data) {
    (void)dlg; WatchDlgCtx *ctx = data;
    g_ptr_array_unref(ctx->rows); g_ptr_array_unref(ctx->dirs);
    app_state_unref(ctx->state); g_free(ctx);
}

void ui_watch_open_dialog(GtkButton *btn, gpointer data) {
    (void)btn; AppState *s = data;
    AdwPreferencesDialog *dlg = ADW_PREFERENCES_DIALOG(adw_preferences_dialog_new());
    adw_dialog_set_title(ADW_DIALOG(dlg), "Auto-Watch Folders");
    GtkWidget *page = adw_preferences_page_new();
    GtkWidget *svc_grp = adw_preferences_group_new();
    GtkWidget *sw = adw_switch_row_new();
    adw_preferences_row_set_title(ADW_PREFERENCES_ROW(sw), "Background Auto-Watch");
    adw_action_row_set_subtitle(ADW_ACTION_ROW(sw), "Monitor folders via systemd user service");
    adw_switch_row_set_active(ADW_SWITCH_ROW(sw), is_watch_active());
    g_signal_connect(sw, "notify::active", G_CALLBACK(on_watch_switch), NULL);
    adw_preferences_group_add(ADW_PREFERENCES_GROUP(svc_grp), sw);

    WatchDlgCtx *ctx = g_new0(WatchDlgCtx, 1);
    ctx->state = app_state_ref(s); ctx->dirs = watch_dirs_load();
    ctx->rows = g_ptr_array_new();
    ctx->group = adw_preferences_group_new();
    adw_preferences_group_set_title(ADW_PREFERENCES_GROUP(ctx->group), "Watched Folders");
    GtkWidget *add_btn = gtk_button_new_from_icon_name("list-add-symbolic");
    gtk_widget_set_tooltip_text(add_btn, "Add Folder"); gtk_widget_add_css_class(add_btn, "flat");
    g_signal_connect(add_btn, "clicked", G_CALLBACK(on_add_dir), ctx);
    adw_preferences_group_set_header_suffix(ADW_PREFERENCES_GROUP(ctx->group), add_btn);
    refresh_watch_list(ctx);

    adw_preferences_page_add(ADW_PREFERENCES_PAGE(page), ADW_PREFERENCES_GROUP(svc_grp));
    adw_preferences_page_add(ADW_PREFERENCES_PAGE(page), ADW_PREFERENCES_GROUP(ctx->group));
    adw_preferences_dialog_add(dlg, ADW_PREFERENCES_PAGE(page));
    g_signal_connect(dlg, "closed", G_CALLBACK(on_dlg_closed), ctx);
    adw_dialog_present(ADW_DIALOG(dlg), GTK_WIDGET(s->win));
}
