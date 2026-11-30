#include "watch.h"
#include "pkg_utils.h"
#include <gio/gio.h>
#include <stdio.h>

static GHashTable *pending;
static const char *self_exe;
static GApplication *watch_app;

GPtrArray *watch_dirs_load(void) {
    GPtrArray *dirs = g_ptr_array_new_with_free_func(g_free);
    char *cfg = g_build_filename(g_get_user_config_dir(), "appimage2deb", "watch.dirs", NULL);
    char *txt = NULL;
    if (g_file_get_contents(cfg, &txt, NULL, NULL)) {
        char **lines = g_strsplit(txt, "\n", -1);
        for (int i = 0; lines[i]; i++) { char *d = g_strstrip(lines[i]); if (*d && *d != '#') g_ptr_array_add(dirs, g_strdup(d)); }
        g_strfreev(lines); g_free(txt);
    } else {
        const char *dl = g_get_user_special_dir(G_USER_DIRECTORY_DOWNLOAD), *dt = g_get_user_special_dir(G_USER_DIRECTORY_DESKTOP);
        if (dl) g_ptr_array_add(dirs, g_strdup(dl));
        if (dt) g_ptr_array_add(dirs, g_strdup(dt));
    }
    g_free(cfg); return dirs;
}

void watch_dirs_save(GPtrArray *dirs) {
    char *dir = g_build_filename(g_get_user_config_dir(), "appimage2deb", NULL);
    g_mkdir_with_parents(dir, 0755);
    char *cfg = g_build_filename(dir, "watch.dirs", NULL);
    GString *out = g_string_new("");
    for (guint i = 0; i < dirs->len; i++)
        g_string_append_printf(out, "%s\n", (char *)g_ptr_array_index(dirs, i));
    g_file_set_contents(cfg, out->str, -1, NULL);
    g_string_free(out, TRUE); g_free(cfg); g_free(dir);
}

static gboolean trigger_open(gpointer data) {
    char *path = data;
    g_hash_table_remove(pending, path);
    if (g_file_test(path, G_FILE_TEST_IS_REGULAR)) {
        printf("Captured: %s\n", path); fflush(stdout);
        char *base = g_path_get_basename(path);
        GNotification *n = g_notification_new("AppImage Captured");
        g_notification_set_body(n, base);
        g_application_send_notification(watch_app, "captured", n);
        g_object_unref(n); g_free(base);
        const char *argv[] = {self_exe, path, NULL};
        g_spawn_async(NULL, (char **)argv, NULL, G_SPAWN_SEARCH_PATH, NULL, NULL, NULL, NULL);
    }
    g_free(path);
    return G_SOURCE_REMOVE;
}

static void on_dir_changed(GFileMonitor *m, GFile *file, GFile *o, GFileMonitorEvent ev, gpointer d) {
    (void)m; (void)o; (void)d;
    if (ev != G_FILE_MONITOR_EVENT_CREATED && ev != G_FILE_MONITOR_EVENT_MOVED_IN &&
        ev != G_FILE_MONITOR_EVENT_CHANGES_DONE_HINT) return;
    char *path = g_file_get_path(file);
    if (!path || !is_appimage_path(path) || g_hash_table_contains(pending, path)) { g_free(path); return; }
    g_hash_table_add(pending, g_strdup(path));
    g_timeout_add_seconds(1, trigger_open, path);
}

static void add_watch_dir(GPtrArray *mons, const char *dir) {
    if (!dir || !*dir || !g_file_test(dir, G_FILE_TEST_IS_DIR)) return;
    GFile *f = g_file_new_for_path(dir); GError *err = NULL;
    GFileMonitor *m = g_file_monitor_directory(f, G_FILE_MONITOR_NONE, NULL, &err);
    g_object_unref(f);
    if (!m) { fprintf(stderr, "Watch failed (%s): %s\n", dir, err ? err->message : "error"); g_clear_error(&err); return; }
    g_signal_connect(m, "changed", G_CALLBACK(on_dir_changed), NULL);
    g_ptr_array_add(mons, m);
    printf("Watching: %s\n", dir);
}

int watch_run(int argc, char **argv) {
    self_exe = argv[0];
    watch_app = g_application_new("local.appimage2deb.watch", G_APPLICATION_DEFAULT_FLAGS);
    g_application_register(watch_app, NULL, NULL);
    pending = g_hash_table_new_full(g_str_hash, g_str_equal, g_free, NULL);
    GPtrArray *mons = g_ptr_array_new_with_free_func(g_object_unref);

    int added = 0;
    for (int i = 1; i < argc; i++) if (argv[i][0] != '-') { add_watch_dir(mons, argv[i]); added++; }
    if (added == 0) {
        GPtrArray *dirs = watch_dirs_load();
        for (guint i = 0; i < dirs->len; i++) add_watch_dir(mons, g_ptr_array_index(dirs, i));
        g_ptr_array_unref(dirs);
    }
    if (mons->len == 0) {
        fprintf(stderr, "Error: no valid directories to watch.\n");
        g_ptr_array_unref(mons); g_hash_table_destroy(pending); g_object_unref(watch_app);
        return 1;
    }
    fflush(stdout);
    GMainLoop *loop = g_main_loop_new(NULL, FALSE);
    g_main_loop_run(loop);
    g_main_loop_unref(loop); g_ptr_array_unref(mons); g_hash_table_destroy(pending); g_object_unref(watch_app);
    return 0;
}
