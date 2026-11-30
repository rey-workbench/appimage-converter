#include "ui_installed.h"
#include "ui_common.h"
#include "deb_pkg_mgr.h"

typedef struct {
    AppState *state;
    char *pkg;
} PkgBtnCtx;

static void on_pkg_ctx_free(gpointer data, GClosure *closure) {
    (void)closure;
    PkgBtnCtx *c = data;
    g_free(c->pkg);
    g_free(c);
}

static void spawn_pkg_app(AppState *s, const char *pkg) {
    char *bin = g_strdup_printf("/usr/bin/%s", pkg);
    char *argv[] = {bin, NULL};
    GError *err = NULL;
    if (!g_spawn_async(NULL, argv, NULL, G_SPAWN_SEARCH_PATH, NULL, NULL, NULL, &err)) {
        ui_set_status_style(s->status_label, "error");
        char *msg = g_strdup_printf("Gagal jalankan %s: %s", pkg, err ? err->message : "error");
        gtk_label_set_text(s->status_label, msg);
        g_free(msg);
        g_clear_error(&err);
    } else {
        ui_set_status_style(s->status_label, "dim-label");
        char *msg = g_strdup_printf("Menjalankan %s...", pkg);
        gtk_label_set_text(s->status_label, msg);
        g_free(msg);
    }
    g_free(bin);
}

static gboolean is_pkg_running(const char *pkg) {
    char *pat = g_strdup_printf("/opt/%s/", pkg);
    char *argv[] = {"pgrep", "-f", pat, NULL};
    int status = 1;
    gboolean ok = g_spawn_sync(NULL, argv, NULL, G_SPAWN_SEARCH_PATH | G_SPAWN_STDOUT_TO_DEV_NULL | G_SPAWN_STDERR_TO_DEV_NULL,
                               NULL, NULL, NULL, NULL, &status, NULL);
    g_free(pat);
    return ok && status == 0;
}

static void on_confirm_restart(AdwAlertDialog *dlg, const char *response, gpointer data) {
    (void)dlg;
    PkgBtnCtx *c = data;
    if (g_strcmp0(response, "restart") == 0) {
        char *pat = g_strdup_printf("/opt/%s/", c->pkg);
        char *argv[] = {"pkill", "-f", pat, NULL};
        g_spawn_sync(NULL, argv, NULL, G_SPAWN_SEARCH_PATH | G_SPAWN_STDERR_TO_DEV_NULL,
                     NULL, NULL, NULL, NULL, NULL, NULL);
        g_free(pat);
        g_usleep(300000);
        spawn_pkg_app(c->state, c->pkg);
    }
    app_state_unref(c->state);
    g_free(c->pkg);
    g_free(c);
}

static void on_launch_clicked(GtkButton *btn, gpointer data) {
    (void)btn;
    PkgBtnCtx *c = data;
    if (is_pkg_running(c->pkg)) {
        AdwAlertDialog *dlg = ADW_ALERT_DIALOG(
            adw_alert_dialog_new("Aplikasi Sudah Berjalan", NULL));
        adw_alert_dialog_format_body(dlg, "\"%s\" sudah aktif. Restart aplikasi?", c->pkg);
        adw_alert_dialog_add_responses(dlg, "cancel", "Batal", "restart", "Restart", NULL);
        adw_alert_dialog_set_response_appearance(dlg, "restart", ADW_RESPONSE_SUGGESTED);
        adw_alert_dialog_set_default_response(dlg, "cancel");
        adw_alert_dialog_set_close_response(dlg, "cancel");

        PkgBtnCtx *rctx = g_new0(PkgBtnCtx, 1);
        rctx->state = app_state_ref(c->state);
        rctx->pkg = g_strdup(c->pkg);
        g_signal_connect(dlg, "response", G_CALLBACK(on_confirm_restart), rctx);
        adw_dialog_present(ADW_DIALOG(dlg), GTK_WIDGET(c->state->win));
        return;
    }
    spawn_pkg_app(c->state, c->pkg);
}

static void on_confirm_uninstall(AdwAlertDialog *dlg, const char *response, gpointer data) {
    (void)dlg;
    PkgBtnCtx *c = data;
    if (g_strcmp0(response, "purge") == 0) {
        app_state_ref(c->state);
        deb_uninstall_start(c->pkg, ui_post_status, c->state);
    }
    app_state_unref(c->state);
    g_free(c->pkg);
    g_free(c);
}

static void on_uninstall_clicked(GtkButton *btn, gpointer data) {
    (void)btn;
    PkgBtnCtx *c = data;
    AdwAlertDialog *dlg = ADW_ALERT_DIALOG(
        adw_alert_dialog_new("Hapus Paket?", NULL));
    adw_alert_dialog_format_body(dlg, "Paket \"%s\" akan dihapus permanen via apt-get purge.", c->pkg);
    adw_alert_dialog_add_responses(dlg, "cancel", "Batal", "purge", "Hapus", NULL);
    adw_alert_dialog_set_response_appearance(dlg, "purge", ADW_RESPONSE_DESTRUCTIVE);
    adw_alert_dialog_set_default_response(dlg, "cancel");
    adw_alert_dialog_set_close_response(dlg, "cancel");

    PkgBtnCtx *confirm_ctx = g_new0(PkgBtnCtx, 1);
    confirm_ctx->state = app_state_ref(c->state);
    confirm_ctx->pkg = g_strdup(c->pkg);
    g_signal_connect(dlg, "response", G_CALLBACK(on_confirm_uninstall), confirm_ctx);
    adw_dialog_present(ADW_DIALOG(dlg), GTK_WIDGET(c->state->win));
}

void ui_installed_refresh(AppState *s) {
    GtkWidget *child = gtk_widget_get_first_child(GTK_WIDGET(s->installed_list));
    while (child) {
        GtkWidget *next = gtk_widget_get_next_sibling(child);
        gtk_list_box_remove(s->installed_list, child);
        child = next;
    }
    GPtrArray *pkgs = deb_list_installed();
    gtk_widget_set_visible(GTK_WIDGET(s->installed_empty), pkgs->len == 0);
    for (guint i = 0; i < pkgs->len; i++) {
        InstalledPkg *p = g_ptr_array_index(pkgs, i);
        GtkWidget *row = adw_action_row_new();
        adw_preferences_row_set_title(ADW_PREFERENCES_ROW(row), p->pkg);

        if (p->size_kb > 0) {
            char *sz = g_format_size(p->size_kb * 1024);
            char *sub = g_strdup_printf("%s • %s", p->ver, sz);
            adw_action_row_set_subtitle(ADW_ACTION_ROW(row), sub);
            g_free(sub);
            g_free(sz);
        } else {
            adw_action_row_set_subtitle(ADW_ACTION_ROW(row), p->ver);
        }

        char *bin = g_strdup_printf("/usr/bin/%s", p->pkg);
        if (g_file_test(bin, G_FILE_TEST_IS_EXECUTABLE)) {
            GtkWidget *run_btn = gtk_button_new_from_icon_name("media-playback-start-symbolic");
            gtk_widget_set_tooltip_text(run_btn, "Jalankan");
            gtk_widget_set_valign(run_btn, GTK_ALIGN_CENTER);
            PkgBtnCtx *rctx = g_new0(PkgBtnCtx, 1);
            rctx->state = s;
            rctx->pkg = g_strdup(p->pkg);
            g_signal_connect_data(run_btn, "clicked", G_CALLBACK(on_launch_clicked),
                                  rctx, on_pkg_ctx_free, 0);
            adw_action_row_add_suffix(ADW_ACTION_ROW(row), run_btn);
        }
        g_free(bin);

        GtkWidget *rm_btn = gtk_button_new_with_label("Hapus");
        gtk_widget_add_css_class(rm_btn, "destructive-action");
        gtk_widget_set_valign(rm_btn, GTK_ALIGN_CENTER);
        PkgBtnCtx *ctx = g_new0(PkgBtnCtx, 1);
        ctx->state = s;
        ctx->pkg = g_strdup(p->pkg);
        g_signal_connect_data(rm_btn, "clicked", G_CALLBACK(on_uninstall_clicked),
                              ctx, on_pkg_ctx_free, 0);
        adw_action_row_add_suffix(ADW_ACTION_ROW(row), rm_btn);
        gtk_list_box_append(s->installed_list, row);
    }
    g_ptr_array_unref(pkgs);
}

static void on_refresh_clicked(GtkButton *btn, gpointer data) {
    (void)btn;
    ui_installed_refresh((AppState *)data);
}

GtkWidget *ui_installed_build_page(AppState *s) {
    GtkWidget *box = gtk_box_new(GTK_ORIENTATION_VERTICAL, 12);
    gtk_widget_set_margin_top(box, 16);
    gtk_widget_set_margin_bottom(box, 16);
    gtk_widget_set_margin_start(box, 20);
    gtk_widget_set_margin_end(box, 20);

    GtkWidget *top = gtk_box_new(GTK_ORIENTATION_HORIZONTAL, 8);
    GtkWidget *lbl = gtk_label_new("Paket .deb buatan app2deb yang terpasang");
    gtk_widget_set_hexpand(lbl, TRUE);
    gtk_label_set_xalign(GTK_LABEL(lbl), 0.0);
    gtk_widget_add_css_class(lbl, "dim-label");
    GtkWidget *ref_btn = gtk_button_new_from_icon_name("view-refresh-symbolic");
    g_signal_connect(ref_btn, "clicked", G_CALLBACK(on_refresh_clicked), s);
    gtk_box_append(GTK_BOX(top), lbl);
    gtk_box_append(GTK_BOX(top), ref_btn);
    gtk_box_append(GTK_BOX(box), top);

    s->installed_empty = GTK_LABEL(gtk_label_new("Belum ada paket terpasang."));
    gtk_widget_add_css_class(GTK_WIDGET(s->installed_empty), "dim-label");
    gtk_box_append(GTK_BOX(box), GTK_WIDGET(s->installed_empty));

    GtkWidget *scroll = gtk_scrolled_window_new();
    gtk_widget_set_vexpand(scroll, TRUE);
    s->installed_list = GTK_LIST_BOX(gtk_list_box_new());
    gtk_widget_add_css_class(GTK_WIDGET(s->installed_list), "boxed-list");
    gtk_list_box_set_selection_mode(s->installed_list, GTK_SELECTION_NONE);
    gtk_scrolled_window_set_child(GTK_SCROLLED_WINDOW(scroll), GTK_WIDGET(s->installed_list));
    gtk_box_append(GTK_BOX(box), scroll);

    ui_installed_refresh(s);
    return box;
}
