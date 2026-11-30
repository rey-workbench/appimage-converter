#include "deb_pkg_mgr.h"
#include <string.h>

typedef struct {
    char *pkg;
    DebStatusCb cb;
    gpointer user_data;
} UninstallArgs;

void installed_pkg_free(InstalledPkg *p) {
    if (!p) return;
    g_free(p->pkg);
    g_free(p->ver);
    g_free(p);
}

GPtrArray *deb_list_installed(void) {
    GPtrArray *list = g_ptr_array_new_with_free_func((GDestroyNotify)installed_pkg_free);
    char *argv[] = {"dpkg-query", "-W", "-f=${Package}\t${Version}\t${Status}\t${Maintainer}\t${Installed-Size}\n", NULL};
    char *out = NULL;
    if (g_spawn_sync(NULL, argv, NULL, G_SPAWN_SEARCH_PATH | G_SPAWN_STDERR_TO_DEV_NULL,
                     NULL, NULL, &out, NULL, NULL, NULL) && out) {
        char **lines = g_strsplit(out, "\n", -1);
        for (int i = 0; lines[i]; i++) {
            char **cols = g_strsplit(lines[i], "\t", 5);
            if (cols[0] && cols[1] && cols[2] && cols[3] &&
                strcmp(cols[2], "install ok installed") == 0 &&
                (strstr(cols[3], "appimage2deb") || strstr(cols[3], "app2deb") ||
                 strcmp(cols[3], "Local <root@localhost>") == 0)) {
                InstalledPkg *p = g_new0(InstalledPkg, 1);
                p->pkg = g_strdup(cols[0]);
                p->ver = g_strdup(cols[1]);
                p->size_kb = cols[4] ? g_ascii_strtoull(cols[4], NULL, 10) : 0;
                g_ptr_array_add(list, p);
            }
            g_strfreev(cols);
        }
        g_strfreev(lines);
    }
    g_free(out);
    return list;
}

char *deb_installed_version(const char *pkg) {
    if (!pkg || !*pkg) return NULL;
    char *argv[] = {"dpkg-query", "-W", "-f=${Status}\t${Version}", (char *)pkg, NULL};
    char *out = NULL, *ver = NULL;
    if (g_spawn_sync(NULL, argv, NULL, G_SPAWN_SEARCH_PATH | G_SPAWN_STDERR_TO_DEV_NULL,
                     NULL, NULL, &out, NULL, NULL, NULL) && out) {
        char **cols = g_strsplit(out, "\t", 2);
        if (cols[0] && cols[1] && strcmp(cols[0], "install ok installed") == 0) {
            ver = g_strdup(cols[1]);
        }
        g_strfreev(cols);
    }
    g_free(out);
    return ver;
}

static gpointer uninstall_thread(gpointer data) {
    UninstallArgs *a = data;
    a->cb(a->user_data, TRUE, "Menghapus paket...", -1.0, NULL);
    char *argv[] = {"pkexec", "apt-get", "purge", "-y", a->pkg, NULL};
    char *out = NULL, *err = NULL;
    int status = 0;
    GError *gerr = NULL;
    gboolean ok = g_spawn_sync(NULL, argv, NULL, G_SPAWN_SEARCH_PATH, NULL, NULL,
                               &out, &err, &status, &gerr);
    char *log = g_strdup_printf("%s%s%s", out ? out : "", (out && err) ? "\n" : "", err ? err : "");
    if (!ok || status != 0) {
        const char *reason = gerr ? gerr->message : (err && *err ? err : "Exit error");
        char *msg = g_strdup_printf("Gagal hapus %s: %s", a->pkg, reason);
        a->cb(a->user_data, FALSE, msg, 0.0, log);
        g_free(msg);
    } else {
        char *msg = g_strdup_printf("Paket %s berhasil dihapus.", a->pkg);
        a->cb(a->user_data, FALSE, msg, 1.0, log);
        g_free(msg);
    }
    g_clear_error(&gerr);
    g_free(log);
    g_free(out);
    g_free(err);
    g_free(a->pkg);
    g_free(a);
    return NULL;
}

void deb_uninstall_start(const char *pkg, DebStatusCb cb, gpointer user_data) {
    UninstallArgs *a = g_new0(UninstallArgs, 1);
    a->pkg = g_strdup(pkg);
    a->cb = cb;
    a->user_data = user_data;
    g_thread_unref(g_thread_new("appimage2deb-uninstall", uninstall_thread, a));
}
