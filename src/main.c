#include "ui.h"
#include "deb_builder.h"
#include "deb_pkg_mgr.h"
#include "deb_update.h"
#include "pkg_utils.h"
#include "watch.h"
#include <stdio.h>
#include <string.h>

static int convert_one(const char *file, const char *pkg_arg, const char *ver_arg,
                       const char *desc_arg, const char *cats_arg, const char *outdir,
                       gboolean auto_install) {
    char *base = g_path_get_basename(file);
    char *pkg = pkg_arg ? sanitize_pkg(pkg_arg) : suggest_pkg_from_filename(base);
    char *ver_auto = ver_arg ? NULL : extract_ver_from_filename(base);
    char *ver = sanitize_ver(ver_arg ? ver_arg : (ver_auto ? ver_auto : "1.0.0"));

    DebBuildOpts opts = {file, pkg, ver, desc_arg, cats_arg, outdir, auto_install};
    char *msg = NULL, *log = NULL;
    int rc = deb_builder_run_sync(&opts, &msg, &log);
    if (rc == 0) printf("%s\n", msg ? msg : "Done.");
    else fprintf(stderr, "%s\n%s\n", msg ? msg : "Failed.", log ? log : "");
    g_free(msg); g_free(log); g_free(ver); g_free(ver_auto); g_free(pkg); g_free(base);
    return rc;
}

static int run_cli(int argc, char **argv) {
    const char *pkg_arg = NULL, *ver_arg = NULL, *desc_arg = NULL;
    const char *cats_arg = NULL, *outdir = NULL;
    gboolean auto_install = TRUE;
    GPtrArray *files = g_ptr_array_new();

    for (int i = 1; i < argc; i++) {
        if (strcmp(argv[i], "--cli") == 0) continue;
        else if (strcmp(argv[i], "--no-install") == 0) auto_install = FALSE;
        else if (strcmp(argv[i], "--pkg") == 0 && i + 1 < argc) pkg_arg = argv[++i];
        else if (strcmp(argv[i], "--ver") == 0 && i + 1 < argc) ver_arg = argv[++i];
        else if (strcmp(argv[i], "--desc") == 0 && i + 1 < argc) desc_arg = argv[++i];
        else if ((strcmp(argv[i], "--categories") == 0 || strcmp(argv[i], "--cat") == 0) && i + 1 < argc) cats_arg = argv[++i];
        else if (strcmp(argv[i], "--out") == 0 && i + 1 < argc) outdir = argv[++i];
        else if (strcmp(argv[i], "--version") == 0 || strcmp(argv[i], "-V") == 0) {
            g_ptr_array_free(files, TRUE);
            printf("appimage2deb %s\n", APP_VERSION);
            return 0;
        } else if (strcmp(argv[i], "--help") == 0 || strcmp(argv[i], "-h") == 0) {
            g_ptr_array_free(files, TRUE);
            printf("Usage: appimage2deb [--cli [--no-install] [--pkg NAME] [--ver VER] [--desc TEXT] [--categories CATS] [--out DIR]] <file.AppImage...>\n"
                   "       appimage2deb --watch [DIR...] | --uninstall <PKG> | --check-update\n");
            return 0;
        } else if (argv[i][0] != '-') {
            g_ptr_array_add(files, argv[i]);
        }
    }

    if (files->len == 0) {
        g_ptr_array_free(files, TRUE); fprintf(stderr, "Error: provide a valid .AppImage file path.\n"); return 1;
    }
    int failed = 0; gboolean batch = files->len > 1;
    if (batch && (pkg_arg || ver_arg)) fprintf(stderr, "Info: --pkg and --ver are ignored in batch mode.\n");
    for (guint i = 0; i < files->len; i++) {
        const char *file = g_ptr_array_index(files, i);
        if (!is_appimage_path(file)) { fprintf(stderr, "Skip (not .AppImage): %s\n", file); failed++; continue; }
        if (batch) printf("[%u/%u] %s\n", i + 1, files->len, file);
        if (convert_one(file, batch ? NULL : pkg_arg, batch ? NULL : ver_arg, desc_arg, cats_arg, outdir, auto_install) != 0) failed++;
    }
    g_ptr_array_free(files, TRUE);
    return failed > 0 ? 1 : 0;
}

int main(int argc, char **argv) {
    for (int i = 1; i < argc; i++) {
        if (strcmp(argv[i], "--watch") == 0) return watch_run(argc, argv);
        if (strcmp(argv[i], "--uninstall") == 0 && i + 1 < argc) {
            char *msg = NULL, *log = NULL;
            int rc = deb_uninstall_sync(argv[i + 1], &msg, &log);
            fprintf(rc ? stderr : stdout, "%s\n", msg ? msg : "");
            g_free(msg); g_free(log); return rc;
        }
        if (strcmp(argv[i], "--check-update") == 0) {
            char *err = NULL, *lat = deb_fetch_latest_version(&err);
            if (!lat) { fprintf(stderr, "Failed: %s\n", err ? err : "error"); g_free(err); return 1; }
            printf("%s (current: %s, latest: %s)\n",
                deb_is_newer_ver(APP_VERSION, lat) ? "Update available" : "Up to date", APP_VERSION, lat);
            g_free(lat); return 0;
        }
        if (strcmp(argv[i], "--cli") == 0 || strcmp(argv[i], "--help") == 0 || strcmp(argv[i], "-h") == 0 ||
            strcmp(argv[i], "--version") == 0 || strcmp(argv[i], "-V") == 0) return run_cli(argc, argv);
    }
    AdwApplication *app = adw_application_new("local.appimage2deb.gui", G_APPLICATION_HANDLES_OPEN);
    g_signal_connect(app, "activate", G_CALLBACK(ui_activate), NULL);
    g_signal_connect(app, "open", G_CALLBACK(ui_open), NULL);
    int status = g_application_run(G_APPLICATION(app), argc, argv);
    g_object_unref(app);
    return status;
}
