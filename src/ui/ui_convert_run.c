#include "ui_convert.h"
#include "ui_common.h"
#include "deb_builder.h"
#include "pkg_utils.h"

typedef struct {
    AppState *state;
    GPtrArray *files;
    char *desc, *cats, *outdir;
    gboolean auto_install;
} BatchArgs;

static gpointer batch_worker_thread(gpointer data) {
    BatchArgs *b = data;
    guint n = b->files->len, ok_cnt = 0, fail_cnt = 0;
    GString *full_log = g_string_new("");

    for (guint i = 0; i < n; i++) {
        const char *file = g_ptr_array_index(b->files, i);
        char *base = g_path_get_basename(file);
        char *pkg = suggest_pkg_from_filename(base);
        char *ver_auto = extract_ver_from_filename(base);
        char *ver = sanitize_ver(ver_auto ? ver_auto : "1.0.0");
        char *status = g_strdup_printf("Processing [%u/%u] %s...", i + 1, n, base);
        ui_post_status(b->state, TRUE, status, (double)i / (double)n, NULL);
        g_free(status);

        DebBuildOpts opts = {file, pkg, ver, b->desc, b->cats, b->outdir, b->auto_install};
        char *msg = NULL, *log = NULL;
        if (deb_builder_run_sync(&opts, &msg, &log) == 0) ok_cnt++;
        else fail_cnt++;

        g_string_append_printf(full_log, "=== [%u/%u] %s ===\n%s\n", i + 1, n, base, msg ? msg : "");
        if (log && *log) g_string_append_printf(full_log, "%s\n", log);
        g_free(msg); g_free(log); g_free(ver); g_free(ver_auto); g_free(pkg); g_free(base);
    }

    char *summary = fail_cnt == 0
        ? g_strdup_printf("Done! %u packages processed.", ok_cnt)
        : g_strdup_printf("Failed: %u succeeded, %u failed out of %u packages.", ok_cnt, fail_cnt, n);
    ui_post_status(b->state, FALSE, summary, fail_cnt == 0 ? 1.0 : 0.0, full_log->str);

    g_free(summary);
    g_string_free(full_log, TRUE);
    g_ptr_array_unref(b->files);
    g_free(b->desc); g_free(b->cats); g_free(b->outdir); g_free(b);
    return NULL;
}

void ui_convert_on_run(GtkButton *btn, gpointer data) {
    (void)btn;
    AppState *s = data;
    const char *desc = gtk_editable_get_text(GTK_EDITABLE(s->desc_row));
    const char *cats = gtk_editable_get_text(GTK_EDITABLE(s->cat_row));
    gboolean auto_install = adw_switch_row_get_active(s->install_switch);
    ui_convert_set_log(s, NULL);

    if (s->batch_files && s->batch_files->len > 1) {
        BatchArgs *b = g_new0(BatchArgs, 1);
        b->state = app_state_ref(s);
        b->files = g_ptr_array_ref(s->batch_files);
        b->desc = g_strdup(desc);
        b->cats = g_strdup(cats);
        b->outdir = g_strdup(s->selected_outdir);
        b->auto_install = auto_install;
        g_thread_unref(g_thread_new("appimage2deb-batch", batch_worker_thread, b));
        return;
    }

    if (!s->selected_file) return;
    char *pkg = sanitize_pkg(gtk_editable_get_text(GTK_EDITABLE(s->pkg_row)));
    char *ver = sanitize_ver(gtk_editable_get_text(GTK_EDITABLE(s->ver_row)));
    gtk_editable_set_text(GTK_EDITABLE(s->pkg_row), pkg);
    gtk_editable_set_text(GTK_EDITABLE(s->ver_row), ver);

    DebBuildOpts opts = {s->selected_file, pkg, ver, desc, cats, s->selected_outdir, auto_install};
    app_state_ref(s);
    deb_builder_start(&opts, ui_post_status, s);
    g_free(pkg);
    g_free(ver);
}
