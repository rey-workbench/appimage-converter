#include "ui_watch_dlg.h"
#include "ui_common.h"
#include "watch.h"

typedef struct { AppState *state; GtkListBox *list; GPtrArray *dirs; } WatchDlgCtx;
static void refresh_watch_list(WatchDlgCtx *ctx);

static gboolean is_watch_active(void) {
    char *argv[] = {"systemctl", "--user", "is-active", "--quiet", "appimage2deb-watch.service", NULL};
    int st = 1;
    return g_spawn_sync(NULL, argv, NULL, G_SPAWN_SEARCH_PATH | G_SPAWN_STDERR_TO_DEV_NULL,
                        NULL, NULL, NULL, NULL, &st, NULL) && st == 0;
}

static gboolean on_watch_switch(GtkSwitch *sw, gboolean active, gpointer data) {
    (void)sw; (void)data;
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
    return FALSE;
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
    GtkWidget *c = gtk_widget_get_first_child(GTK_WIDGET(ctx->list));
    while (c) { GtkWidget *n = gtk_widget_get_next_sibling(c); gtk_list_box_remove(ctx->list, c); c = n; }
    for (guint i = 0; i < ctx->dirs->len; i++) {
        GtkWidget *row = adw_action_row_new();
        adw_preferences_row_set_title(ADW_PREFERENCES_ROW(row), g_ptr_array_index(ctx->dirs, i));
        GtkWidget *rm = gtk_button_new_from_icon_name("user-trash-symbolic");
        gtk_widget_set_valign(rm, GTK_ALIGN_CENTER);
        g_object_set_data(G_OBJECT(rm), "idx", GUINT_TO_POINTER(i));
        g_signal_connect(rm, "clicked", G_CALLBACK(on_rm_dir), ctx);
        adw_action_row_add_suffix(ADW_ACTION_ROW(row), rm); gtk_list_box_append(ctx->list, row);
    }
}
static void on_dlg_closed(AdwDialog *dlg, gpointer data) {
    (void)dlg; WatchDlgCtx *ctx = data;
    g_ptr_array_unref(ctx->dirs); app_state_unref(ctx->state); g_free(ctx);
}

void ui_watch_open_dialog(GtkButton *btn, gpointer data) {
    (void)btn; AppState *s = data;
    AdwDialog *dlg = adw_dialog_new();
    adw_dialog_set_title(dlg, "Auto-Watch Folders"); adw_dialog_set_content_width(dlg, 380);
    GtkWidget *box = gtk_box_new(GTK_ORIENTATION_VERTICAL, 12);
    gtk_widget_set_margin_top(box, 16); gtk_widget_set_margin_bottom(box, 16);
    gtk_widget_set_margin_start(box, 16); gtk_widget_set_margin_end(box, 16);
    GtkWidget *sw_list = gtk_list_box_new();
    gtk_widget_add_css_class(sw_list, "boxed-list");
    gtk_list_box_set_selection_mode(GTK_LIST_BOX(sw_list), GTK_SELECTION_NONE);
    GtkWidget *sw_row = adw_action_row_new();
    adw_preferences_row_set_title(ADW_PREFERENCES_ROW(sw_row), "Background Auto-Watch");
    adw_action_row_set_subtitle(ADW_ACTION_ROW(sw_row), "systemd user service");
    GtkWidget *sw = gtk_switch_new(); gtk_switch_set_active(GTK_SWITCH(sw), is_watch_active());
    gtk_widget_set_valign(sw, GTK_ALIGN_CENTER);
    g_signal_connect(sw, "state-set", G_CALLBACK(on_watch_switch), NULL);
    adw_action_row_add_suffix(ADW_ACTION_ROW(sw_row), sw);
    gtk_list_box_append(GTK_LIST_BOX(sw_list), sw_row);

    WatchDlgCtx *ctx = g_new0(WatchDlgCtx, 1);
    ctx->state = app_state_ref(s); ctx->dirs = watch_dirs_load();
    ctx->list = GTK_LIST_BOX(gtk_list_box_new());
    gtk_widget_add_css_class(GTK_WIDGET(ctx->list), "boxed-list");
    gtk_list_box_set_selection_mode(ctx->list, GTK_SELECTION_NONE);
    refresh_watch_list(ctx);
    GtkWidget *add_btn = gtk_button_new_with_label("Add Folder"); gtk_widget_add_css_class(add_btn, "pill");
    g_signal_connect(add_btn, "clicked", G_CALLBACK(on_add_dir), ctx);
    GtkWidget *items[] = {sw_list, GTK_WIDGET(ctx->list), add_btn};
    for (guint i = 0; i < 3; i++) gtk_box_append(GTK_BOX(box), items[i]);
    GtkWidget *tv = adw_toolbar_view_new();
    adw_toolbar_view_add_top_bar(ADW_TOOLBAR_VIEW(tv), adw_header_bar_new());
    adw_toolbar_view_set_content(ADW_TOOLBAR_VIEW(tv), box);
    adw_dialog_set_child(dlg, tv);
    g_signal_connect(dlg, "closed", G_CALLBACK(on_dlg_closed), ctx);
    adw_dialog_present(dlg, GTK_WIDGET(s->win));
}
