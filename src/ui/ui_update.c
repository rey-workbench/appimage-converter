#include "ui_update.h"
#include "ui_common.h"
#include <stdio.h>
#include <string.h>

typedef struct { AppState *state; char *latest; char *err; } CheckRes;

static void parse_ver(const char *s, int *a, int *b, int *c) {
    *a = *b = *c = 0;
    if (s && (*s == 'v' || *s == 'V')) s++;
    if (s) sscanf(s, "%d.%d.%d", a, b, c);
}

static gboolean is_newer(const char *cur, const char *lat) {
    int c1, c2, c3, l1, l2, l3;
    parse_ver(cur, &c1, &c2, &c3); parse_ver(lat, &l1, &l2, &l3);
    return l1 != c1 ? l1 > c1 : (l2 != c2 ? l2 > c2 : l3 > c3);
}

static gpointer apt_upgrade_thread(gpointer data) {
    AppState *s = data;
    ui_post_status(s, TRUE, "Updating appimage2deb via apt...", -1.0, NULL);
    char *argv[] = {"pkexec", "sh", "-c", "apt-get update && apt-get install -y appimage2deb", NULL};
    char *out = NULL, *err = NULL;
    int st = 0;
    GError *gerr = NULL;
    gboolean ok = g_spawn_sync(NULL, argv, NULL, G_SPAWN_SEARCH_PATH, NULL, NULL, &out, &err, &st, &gerr);
    char *log = g_strdup_printf("%s%s%s", out ? out : "", (out && err) ? "\n" : "", err ? err : "");
    char *msg = (ok && st == 0)
        ? g_strdup("Updated! Restart appimage2deb to use the new version.")
        : g_strdup_printf("Failed to update: %s", gerr ? gerr->message : (err && *err ? err : "Exit error"));
    ui_post_status(s, FALSE, msg, (ok && st == 0) ? 1.0 : 0.0, log);
    g_free(msg); g_free(log); g_free(out); g_free(err); g_clear_error(&gerr);
    return NULL;
}

static void on_update_resp(AdwAlertDialog *dlg, const char *resp, gpointer data) {
    (void)dlg; AppState *s = data;
    if (g_strcmp0(resp, "upgrade") == 0)
        g_thread_unref(g_thread_new("appimage2deb-upgrade", apt_upgrade_thread, app_state_ref(s)));
    app_state_unref(s);
}

static void check_res_free(gpointer data) {
    CheckRes *r = data;
    app_state_unref(r->state); g_free(r->latest); g_free(r->err); g_free(r);
}

static gboolean show_check_result(gpointer data) {
    CheckRes *r = data;
    AppState *s = r->state;
    if (s->destroyed) return G_SOURCE_REMOVE;
    AdwAlertDialog *dlg = NULL;
    if (r->err) {
        dlg = ADW_ALERT_DIALOG(adw_alert_dialog_new("Update Check Failed", r->err));
        adw_alert_dialog_add_response(dlg, "ok", "OK");
    } else if (is_newer(APP_VERSION, r->latest)) {
        char *body = g_strdup_printf("New version %s is available (current: %s).", r->latest, APP_VERSION);
        dlg = ADW_ALERT_DIALOG(adw_alert_dialog_new("Update Available", body));
        adw_alert_dialog_add_responses(dlg, "close", "Later", "upgrade", "Update via APT", NULL);
        adw_alert_dialog_set_response_appearance(dlg, "upgrade", ADW_RESPONSE_SUGGESTED);
        g_signal_connect(dlg, "response", G_CALLBACK(on_update_resp), app_state_ref(s));
        g_free(body);
    } else {
        char *body = g_strdup_printf("You are running the latest version (%s).", APP_VERSION);
        dlg = ADW_ALERT_DIALOG(adw_alert_dialog_new("Up to Date", body));
        adw_alert_dialog_add_response(dlg, "ok", "OK");
        g_free(body);
    }
    adw_dialog_present(ADW_DIALOG(dlg), GTK_WIDGET(s->win));
    return G_SOURCE_REMOVE;
}

static gpointer check_thread(gpointer data) {
    AppState *s = data;
    char *argv[] = {"curl", "-fsSL", "--max-time", "8",
        "https://api.github.com/repos/rey-workbench/appimage2deb/releases/latest", NULL};
    char *out = NULL, *err = NULL;
    int st = 0;
    GError *gerr = NULL;
    gboolean ok = g_spawn_sync(NULL, argv, NULL, G_SPAWN_SEARCH_PATH, NULL, NULL, &out, &err, &st, &gerr);
    CheckRes *r = g_new0(CheckRes, 1);
    r->state = s;
    const char *p = (ok && st == 0 && out) ? strstr(out, "\"tag_name\"") : NULL;
    const char *q1 = p ? strchr(p + 10, '"') : NULL;
    const char *q2 = q1 ? strchr(q1 + 1, '"') : NULL;
    if (q1 && q2 && q2 > q1 + 1) r->latest = g_strndup(q1 + 1, q2 - q1 - 1);
    else r->err = g_strdup(gerr ? gerr->message : (err && *err ? err : "Could not fetch release info."));
    g_free(out); g_free(err); g_clear_error(&gerr);
    g_idle_add_full(G_PRIORITY_DEFAULT_IDLE, show_check_result, r, check_res_free);
    return NULL;
}

void ui_update_check(GtkButton *btn, gpointer data) {
    (void)btn;
    AppState *s = data;
    g_thread_unref(g_thread_new("appimage2deb-update", check_thread, app_state_ref(s)));
}
