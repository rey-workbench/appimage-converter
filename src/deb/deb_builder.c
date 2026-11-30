#include "deb_builder.h"
#include "deb_script.h"
#include <string.h>

typedef struct {
    char *appimage, *pkg, *ver, *desc, *categories, *outdir;
    gboolean auto_install;
    DebStatusCb status_cb;
    gpointer user_data;
} WorkerArgs;

static char *sanitize_single_line(const char *s) {
    if (!s) return g_strdup("");
    GString *out = g_string_new("");
    for (const char *p = s; *p; p++) {
        g_string_append_c(out, (*p == '\n' || *p == '\r') ? ' ' : *p);
    }
    return g_string_free(out, FALSE);
}

int deb_builder_run_sync(const DebBuildOpts *opts, char **out_msg, char **out_log) {
    char **envp = g_get_environ();
    char *desc = sanitize_single_line(opts->desc);
    char *cats = sanitize_single_line(opts->categories);

    envp = g_environ_setenv(envp, "APPIMAGE", opts->appimage, TRUE);
    envp = g_environ_setenv(envp, "PKG", opts->pkg, TRUE);
    envp = g_environ_setenv(envp, "VER", opts->ver, TRUE);
    envp = g_environ_setenv(envp, "DESC", desc, TRUE);
    envp = g_environ_setenv(envp, "CATEGORIES", cats, TRUE);
    envp = g_environ_setenv(envp, "OUTDIR", opts->outdir ? opts->outdir : "", TRUE);
    envp = g_environ_setenv(envp, "AUTO_INSTALL", opts->auto_install ? "1" : "0", TRUE);

    char *argv[] = {"/bin/bash", "-c", (char *)DEB_BUILD_SCRIPT, NULL};
    char *out = NULL, *err = NULL;
    int exit_status = 0;
    GError *gerr = NULL;

    gboolean ok = g_spawn_sync(NULL, argv, envp, 0, NULL, NULL, &out, &err, &exit_status, &gerr);
    GString *log = g_string_new("");
    if (out && *out) g_string_append(log, out);
    if (err && *err) {
        if (log->len > 0) g_string_append_c(log, '\n');
        g_string_append(log, err);
    }

    int rc = (!ok || exit_status != 0) ? 1 : 0;
    if (out_msg) {
        if (rc != 0) {
            const char *reason = gerr ? gerr->message : (err && *err ? err : "Exit error");
            *out_msg = g_strdup_printf("Gagal: %s", reason);
        } else {
            const char *marker = out ? strstr(out, "OUTFILE:") : NULL;
            char *path = marker ? g_strstrip(g_strdup(marker + 8)) : g_strdup("");
            *out_msg = g_strdup_printf("Selesai! %s\n%s",
                opts->auto_install ? "Paket sudah ter-install via dpkg." : "File .deb berhasil dibuat:",
                path);
            g_free(path);
        }
    }

    if (out_log) *out_log = g_string_free(log, FALSE);
    else g_string_free(log, TRUE);

    g_clear_error(&gerr);
    g_free(out);
    g_free(err);
    g_free(desc);
    g_free(cats);
    g_strfreev(envp);
    return rc;
}

static gpointer worker_thread(gpointer data) {
    WorkerArgs *a = data;
    a->status_cb(a->user_data, TRUE, "Mengekstrak & membangun paket .deb...", -1.0, NULL);
    DebBuildOpts opts = {a->appimage, a->pkg, a->ver, a->desc, a->categories, a->outdir, a->auto_install};
    char *msg = NULL, *log = NULL;
    int rc = deb_builder_run_sync(&opts, &msg, &log);
    a->status_cb(a->user_data, FALSE, msg, rc == 0 ? 1.0 : 0.0, log);
    g_free(msg); g_free(log);
    g_free(a->appimage); g_free(a->pkg); g_free(a->ver);
    g_free(a->desc); g_free(a->categories); g_free(a->outdir);
    g_free(a);
    return NULL;
}

void deb_builder_start(const DebBuildOpts *opts, DebStatusCb status_cb, gpointer user_data) {
    WorkerArgs *a = g_new0(WorkerArgs, 1);
    a->appimage = g_strdup(opts->appimage);
    a->pkg = g_strdup(opts->pkg);
    a->ver = g_strdup(opts->ver);
    a->desc = g_strdup(opts->desc);
    a->categories = g_strdup(opts->categories);
    a->outdir = g_strdup(opts->outdir);
    a->auto_install = opts->auto_install;
    a->status_cb = status_cb;
    a->user_data = user_data;
    g_thread_unref(g_thread_new("appimage2deb-worker", worker_thread, a));
}
