#include "ui.h"
#include "deb_builder.h"
#include "pkg_utils.h"
#include <stdio.h>
#include <string.h>

static int run_cli(int argc, char **argv) {
    const char *file = NULL, *pkg_arg = NULL, *ver_arg = NULL, *outdir = NULL;
    gboolean auto_install = TRUE;

    for (int i = 1; i < argc; i++) {
        if (strcmp(argv[i], "--cli") == 0) continue;
        else if (strcmp(argv[i], "--no-install") == 0) auto_install = FALSE;
        else if (strcmp(argv[i], "--pkg") == 0 && i + 1 < argc) pkg_arg = argv[++i];
        else if (strcmp(argv[i], "--ver") == 0 && i + 1 < argc) ver_arg = argv[++i];
        else if (strcmp(argv[i], "--out") == 0 && i + 1 < argc) outdir = argv[++i];
        else if (strcmp(argv[i], "--version") == 0 || strcmp(argv[i], "-V") == 0) {
            printf("app2deb %s\n", APP_VERSION);
            return 0;
        } else if (strcmp(argv[i], "--help") == 0 || strcmp(argv[i], "-h") == 0) {
            printf("Usage: app2deb [--cli [--no-install] [--pkg NAME] [--ver VER] [--out DIR]] <file.AppImage>\n");
            return 0;
        } else if (argv[i][0] != '-') {
            file = argv[i];
        }
    }

    if (!file || !is_appimage_path(file)) {
        fprintf(stderr, "Error: berikan path file .AppImage yang valid.\n");
        return 1;
    }

    char *base = g_path_get_basename(file);
    char *pkg = pkg_arg ? sanitize_pkg(pkg_arg) : suggest_pkg_from_filename(base);
    char *ver_auto = ver_arg ? NULL : extract_ver_from_filename(base);
    char *ver = sanitize_ver(ver_arg ? ver_arg : (ver_auto ? ver_auto : "1.0.0"));

    DebBuildOpts opts = {
        .appimage = file,
        .pkg = pkg,
        .ver = ver,
        .outdir = outdir,
        .auto_install = auto_install,
    };
    char *msg = NULL, *log = NULL;
    int rc = deb_builder_run_sync(&opts, &msg, &log);
    if (rc == 0) printf("%s\n", msg ? msg : "Selesai.");
    else fprintf(stderr, "%s\n%s\n", msg ? msg : "Gagal.", log ? log : "");

    g_free(msg);
    g_free(log);
    g_free(ver);
    g_free(ver_auto);
    g_free(pkg);
    g_free(base);
    return rc;
}

int main(int argc, char **argv) {
    for (int i = 1; i < argc; i++) {
        if (strcmp(argv[i], "--cli") == 0 || strcmp(argv[i], "--help") == 0 || strcmp(argv[i], "-h") == 0 ||
            strcmp(argv[i], "--version") == 0 || strcmp(argv[i], "-V") == 0) {
            return run_cli(argc, argv);
        }
    }
    AdwApplication *app = adw_application_new("local.app2deb.gui", G_APPLICATION_HANDLES_OPEN);
    g_signal_connect(app, "activate", G_CALLBACK(ui_activate), NULL);
    g_signal_connect(app, "open", G_CALLBACK(ui_open), NULL);
    int status = g_application_run(G_APPLICATION(app), argc, argv);
    g_object_unref(app);
    return status;
}
