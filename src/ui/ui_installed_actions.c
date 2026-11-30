#include "ui_installed.h"
#include "ui_common.h"
#include "deb_pkg_mgr.h"

typedef struct { AppState *state; char *pkg; } PkgBtnCtx;

static void on_pkg_ctx_free(gpointer data, GClosure *closure) {
    (void)closure; PkgBtnCtx *c = data; g_free(c->pkg); g_free(c);
}

static gboolean clear_launch_status(gpointer data) {
    AppState *s = data;
    if (!s->destroyed && g_str_has_prefix(gtk_label_get_text(s->status_label), "Launching "))
        gtk_label_set_text(s->status_label, "");
    app_state_unref(s);
    return G_SOURCE_REMOVE;
}

static void spawn_pkg_app(AppState *s, const char *pkg) {
    char *bin = g_strdup_printf("/usr/bin/%s", pkg);
    char *argv[] = {bin, NULL};
    GError *err = NULL;
    gboolean ok = g_spawn_async(NULL, argv, NULL, G_SPAWN_SEARCH_PATH, NULL, NULL, NULL, &err);
    ui_set_status_style(s->status_label, ok ? "dim-label" : "error");
    char *msg = ok ? g_strdup_printf("Launching %s...", pkg)
                   : g_strdup_printf("Failed to launch %s: %s", pkg, err ? err->message : "error");
    gtk_label_set_text(s->status_label, msg);
    if (ok) g_timeout_add_seconds(3, clear_launch_status, app_state_ref(s));
    g_free(msg); g_clear_error(&err); g_free(bin);
}

static void on_dialog_resp(AdwAlertDialog *dlg, const char *resp, gpointer data) {
    (void)dlg; PkgBtnCtx *c = data;
    if (g_strcmp0(resp, "restart") == 0) {
        char *pat = g_strdup_printf("/opt/%s/", c->pkg);
        char *argv[] = {"pkill", "-f", pat, NULL};
        g_spawn_sync(NULL, argv, NULL, G_SPAWN_SEARCH_PATH | G_SPAWN_STDERR_TO_DEV_NULL, NULL, NULL, NULL, NULL, NULL, NULL);
        g_free(pat); g_usleep(300000); spawn_pkg_app(c->state, c->pkg);
    } else if (g_strcmp0(resp, "purge") == 0) {
        app_state_ref(c->state); deb_uninstall_start(c->pkg, ui_post_status, c->state);
    }
    app_state_unref(c->state); g_free(c->pkg); g_free(c);
}

static void show_confirm(AppState *s, const char *pkg, const char *title, const char *body_fmt,
                         const char *ok_id, const char *ok_lbl, AdwResponseAppearance app) {
    AdwAlertDialog *dlg = ADW_ALERT_DIALOG(adw_alert_dialog_new(title, NULL));
    adw_alert_dialog_format_body(dlg, body_fmt, pkg);
    adw_alert_dialog_add_responses(dlg, "cancel", "Cancel", ok_id, ok_lbl, NULL);
    adw_alert_dialog_set_response_appearance(dlg, ok_id, app);
    adw_alert_dialog_set_default_response(dlg, "cancel");
    adw_alert_dialog_set_close_response(dlg, "cancel");
    PkgBtnCtx *ctx = g_new0(PkgBtnCtx, 1);
    ctx->state = app_state_ref(s); ctx->pkg = g_strdup(pkg);
    g_signal_connect(dlg, "response", G_CALLBACK(on_dialog_resp), ctx);
    adw_dialog_present(ADW_DIALOG(dlg), GTK_WIDGET(s->win));
}

static void on_launch_clicked(GtkButton *btn, gpointer data) {
    (void)btn; PkgBtnCtx *c = data;
    char *pat = g_strdup_printf("/opt/%s/", c->pkg), *argv[] = {"pgrep", "-f", pat, NULL};
    int st = 1;
    gboolean ok = g_spawn_sync(NULL, argv, NULL, G_SPAWN_SEARCH_PATH | G_SPAWN_STDOUT_TO_DEV_NULL | G_SPAWN_STDERR_TO_DEV_NULL,
        NULL, NULL, NULL, NULL, &st, NULL);
    g_free(pat);
    if (ok && st == 0) show_confirm(c->state, c->pkg, "App Already Running",
        "\"%s\" is already running. Restart it?", "restart", "Restart", ADW_RESPONSE_SUGGESTED);
    else spawn_pkg_app(c->state, c->pkg);
}

static void on_uninstall_clicked(GtkButton *btn, gpointer data) {
    (void)btn; PkgBtnCtx *c = data;
    show_confirm(c->state, c->pkg, "Remove Package?",
        "\"%s\" will be permanently removed via apt-get purge.", "purge", "Remove", ADW_RESPONSE_DESTRUCTIVE);
}

static void on_upd_clicked(GtkButton *btn, gpointer data) {
    (void)btn; PkgBtnCtx *c = data; ui_installed_pick_update(c->state, c->pkg);
}

static void add_row_btn(AppState *s, GtkWidget *row, const char *pkg, const char *icon,
                        const char *tip, const char *css, GCallback cb) {
    GtkWidget *btn = gtk_button_new_from_icon_name(icon);
    gtk_widget_add_css_class(btn, "flat");
    if (css) gtk_widget_add_css_class(btn, css);
    gtk_widget_set_tooltip_text(btn, tip);
    gtk_widget_set_valign(btn, GTK_ALIGN_CENTER);
    PkgBtnCtx *ctx = g_new0(PkgBtnCtx, 1); ctx->state = s; ctx->pkg = g_strdup(pkg);
    g_signal_connect_data(btn, "clicked", cb, ctx, on_pkg_ctx_free, 0);
    adw_action_row_add_suffix(ADW_ACTION_ROW(row), btn);
}

void ui_installed_add_row_actions(AppState *s, GtkWidget *row, const char *pkg) {
    char *bin = g_strdup_printf("/usr/bin/%s", pkg);
    if (g_file_test(bin, G_FILE_TEST_IS_EXECUTABLE))
        add_row_btn(s, row, pkg, "media-playback-start-symbolic", "Launch", NULL, G_CALLBACK(on_launch_clicked));
    g_free(bin);
    add_row_btn(s, row, pkg, "software-update-available-symbolic", "Update from AppImage", NULL, G_CALLBACK(on_upd_clicked));
    add_row_btn(s, row, pkg, "user-trash-symbolic", "Remove", "error", G_CALLBACK(on_uninstall_clicked));
}
