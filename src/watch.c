#include "watch.h"
#include "pkg_utils.h"
#include <gio/gio.h>
#include <stdio.h>

static GHashTable *pending;
static const char *self_exe;

static gboolean trigger_open(gpointer data) {
    char *path = data;
    g_hash_table_remove(pending, path);
    if (g_file_test(path, G_FILE_TEST_IS_REGULAR)) {
        printf("Captured: %s\n", path);
        fflush(stdout);
        const char *argv[] = {self_exe, path, NULL};
        g_spawn_async(NULL, (char **)argv, NULL, G_SPAWN_SEARCH_PATH, NULL, NULL, NULL, NULL);
    }
    g_free(path);
    return G_SOURCE_REMOVE;
}

static void on_dir_changed(GFileMonitor *mon, GFile *file, GFile *other,
                           GFileMonitorEvent ev, gpointer data) {
    (void)mon; (void)other; (void)data;
    if (ev != G_FILE_MONITOR_EVENT_CREATED &&
        ev != G_FILE_MONITOR_EVENT_MOVED_IN &&
        ev != G_FILE_MONITOR_EVENT_CHANGES_DONE_HINT) return;
    char *path = g_file_get_path(file);
    if (!path || !is_appimage_path(path)) { g_free(path); return; }
    if (g_hash_table_contains(pending, path)) { g_free(path); return; }
    g_hash_table_add(pending, g_strdup(path));
    g_timeout_add_seconds(1, trigger_open, path);
}

static void add_watch_dir(GPtrArray *mons, const char *dir) {
    if (!dir || !*dir || !g_file_test(dir, G_FILE_TEST_IS_DIR)) return;
    GFile *f = g_file_new_for_path(dir);
    GError *err = NULL;
    GFileMonitor *m = g_file_monitor_directory(f, G_FILE_MONITOR_NONE, NULL, &err);
    g_object_unref(f);
    if (!m) {
        fprintf(stderr, "Watch failed (%s): %s\n", dir, err ? err->message : "error");
        g_clear_error(&err);
        return;
    }
    g_signal_connect(m, "changed", G_CALLBACK(on_dir_changed), NULL);
    g_ptr_array_add(mons, m);
    printf("Watching: %s\n", dir);
}

static void load_default_dirs(GPtrArray *mons) {
    char *cfg = g_build_filename(g_get_user_config_dir(), "appimage2deb", "watch.dirs", NULL);
    char *txt = NULL;
    if (g_file_get_contents(cfg, &txt, NULL, NULL)) {
        char **lines = g_strsplit(txt, "\n", -1);
        for (int i = 0; lines[i]; i++) {
            char *d = g_strstrip(lines[i]);
            if (*d && *d != '#') add_watch_dir(mons, d);
        }
        g_strfreev(lines);
        g_free(txt);
    } else {
        add_watch_dir(mons, g_get_user_special_dir(G_USER_DIRECTORY_DOWNLOAD));
        add_watch_dir(mons, g_get_user_special_dir(G_USER_DIRECTORY_DESKTOP));
    }
    g_free(cfg);
}

int watch_run(int argc, char **argv) {
    self_exe = argv[0];
    pending = g_hash_table_new_full(g_str_hash, g_str_equal, g_free, NULL);
    GPtrArray *mons = g_ptr_array_new_with_free_func(g_object_unref);

    int added = 0;
    for (int i = 1; i < argc; i++) {
        if (argv[i][0] != '-') { add_watch_dir(mons, argv[i]); added++; }
    }
    if (added == 0) load_default_dirs(mons);

    if (mons->len == 0) {
        fprintf(stderr, "Error: no valid directories to watch.\n");
        g_ptr_array_unref(mons);
        g_hash_table_destroy(pending);
        return 1;
    }

    fflush(stdout);
    GMainLoop *loop = g_main_loop_new(NULL, FALSE);
    g_main_loop_run(loop);
    g_main_loop_unref(loop);
    g_ptr_array_unref(mons);
    g_hash_table_destroy(pending);
    return 0;
}
