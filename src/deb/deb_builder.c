#include "deb_builder.h"
#include "deb_script.h"
#include <gio/gio.h>
#include <stdlib.h>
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
    for (const char *p = s; *p; p++) g_string_append_c(out, (*p == '\n' || *p == '\r') ? ' ' : *p);
    return g_string_free(out, FALSE);
}

static int run_build(const DebBuildOpts *opts, DebStatusCb cb, gpointer ud, char **out_msg, char **out_log) {
    char **envp = g_get_environ();
    char *desc = sanitize_single_line(opts->desc), *cats = sanitize_single_line(opts->categories);
    envp = g_environ_setenv(envp, "APPIMAGE", opts->appimage, TRUE);
    envp = g_environ_setenv(envp, "PKG", opts->pkg, TRUE);
    envp = g_environ_setenv(envp, "VER", opts->ver, TRUE);
    envp = g_environ_setenv(envp, "DESC", desc, TRUE);
    envp = g_environ_setenv(envp, "CATEGORIES", cats, TRUE);
    envp = g_environ_setenv(envp, "OUTDIR", opts->outdir ? opts->outdir : "", TRUE);
    envp = g_environ_setenv(envp, "AUTO_INSTALL", opts->auto_install ? "1" : "0", TRUE);

    GSubprocessLauncher *launcher = g_subprocess_launcher_new(G_SUBPROCESS_FLAGS_STDOUT_PIPE | G_SUBPROCESS_FLAGS_STDERR_MERGE);
    g_subprocess_launcher_set_environ(launcher, envp);
    GError *gerr = NULL;
    const char *argv[] = {"/bin/bash", "-c", DEB_BUILD_SCRIPT, NULL};
    GSubprocess *proc = g_subprocess_launcher_spawnv(launcher, argv, &gerr);
    g_object_unref(launcher);

    GString *log = g_string_new("");
    char *out_path = NULL;
    gboolean ok = FALSE;
    if (proc) {
        GDataInputStream *ds = g_data_input_stream_new(g_subprocess_get_stdout_pipe(proc));
        char *line = NULL;
        while ((line = g_data_input_stream_read_line(ds, NULL, NULL, NULL)) != NULL) {
            if (g_str_has_prefix(line, "STEP:") && cb) {
                char **p = g_strsplit(line + 5, ":", 2);
                if (p[0] && p[1]) cb(ud, TRUE, p[1], g_ascii_strtod(p[0], NULL) / 100.0, NULL);
                g_strfreev(p);
            } else if (g_str_has_prefix(line, "OUTFILE:")) {
                g_free(out_path);
                out_path = g_strstrip(g_strdup(line + 8));
            } else if (*line) {
                if (log->len > 0) g_string_append_c(log, '\n');
                g_string_append(log, line);
            }
            g_free(line);
        }
        g_object_unref(ds);
        ok = g_subprocess_wait_check(proc, NULL, &gerr);
        g_object_unref(proc);
    }

    int rc = ok ? 0 : 1;
    if (out_msg) {
        if (rc != 0) *out_msg = g_strdup_printf("Failed: %s", gerr ? gerr->message : (log->len ? log->str : "Exit error"));
        else *out_msg = g_strdup_printf("Done! %s\n%s",
            opts->auto_install ? "Package installed via dpkg." : ".deb package created:",
            out_path ? out_path : "");
    }
    if (out_log) *out_log = g_string_free(log, FALSE);
    else g_string_free(log, TRUE);
    g_clear_error(&gerr); g_free(out_path); g_free(desc); g_free(cats); g_strfreev(envp);
    return rc;
}

int deb_builder_run_sync(const DebBuildOpts *opts, char **out_msg, char **out_log) {
    return run_build(opts, NULL, NULL, out_msg, out_log);
}

static gpointer worker_thread(gpointer data) {
    WorkerArgs *a = data;
    DebBuildOpts opts = {a->appimage, a->pkg, a->ver, a->desc, a->categories, a->outdir, a->auto_install};
    char *msg = NULL, *log = NULL;
    int rc = run_build(&opts, a->status_cb, a->user_data, &msg, &log);
    a->status_cb(a->user_data, FALSE, msg, rc == 0 ? 1.0 : 0.0, log);
    g_free(msg); g_free(log);
    g_free(a->appimage); g_free(a->pkg); g_free(a->ver);
    g_free(a->desc); g_free(a->categories); g_free(a->outdir); g_free(a);
    return NULL;
}

void deb_builder_start(const DebBuildOpts *opts, DebStatusCb status_cb, gpointer user_data) {
    WorkerArgs *a = g_new0(WorkerArgs, 1);
    a->appimage = g_strdup(opts->appimage); a->pkg = g_strdup(opts->pkg);
    a->ver = g_strdup(opts->ver); a->desc = g_strdup(opts->desc);
    a->categories = g_strdup(opts->categories); a->outdir = g_strdup(opts->outdir);
    a->auto_install = opts->auto_install; a->status_cb = status_cb; a->user_data = user_data;
    g_thread_unref(g_thread_new("appimage2deb-worker", worker_thread, a));
}
