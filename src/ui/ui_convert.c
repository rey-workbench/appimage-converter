#include "ui_convert.h"
#include "ui_common.h"
#include "pkg_utils.h"

void ui_convert_set_log(AppState *s, const char *log_text) {
    GtkTextBuffer *buf = gtk_text_view_get_buffer(s->log_view);
    if (log_text && *log_text) {
        gtk_text_buffer_set_text(buf, log_text, -1);
        gtk_widget_set_visible(GTK_WIDGET(s->log_expander), TRUE);
    } else {
        gtk_text_buffer_set_text(buf, "", 0);
        gtk_widget_set_visible(GTK_WIDGET(s->log_expander), FALSE);
        gtk_expander_set_expanded(s->log_expander, FALSE);
    }
}

static void reset_selection_ui(AppState *s, const char *title, const char *sub,
                               const char *dir, gboolean multi) {
    gtk_image_set_from_icon_name(s->drop_icon, "package-x-generic-symbolic");
    gtk_label_set_text(s->file_label, title);
    gtk_label_set_text(s->file_sub, sub);
    gtk_widget_set_sensitive(GTK_WIDGET(s->pkg_row), !multi);
    gtk_widget_set_sensitive(GTK_WIDGET(s->ver_row), !multi);
    if (!s->selected_outdir) adw_action_row_set_subtitle(s->outdir_row, dir);
    gtk_widget_set_sensitive(GTK_WIDGET(s->convert_btn), TRUE);
    ui_set_status_style(s->status_label, "dim-label");
    gtk_label_set_text(s->status_label, "");
    ui_convert_set_log(s, NULL);
}

void ui_convert_set_appimage(AppState *s, const char *path) {
    if (!is_appimage_path(path)) {
        ui_set_status_style(s->status_label, "error");
        gtk_label_set_text(s->status_label, "File harus berekstensi .AppImage");
        return;
    }
    if (s->batch_files) { g_ptr_array_unref(s->batch_files); s->batch_files = NULL; }
    g_free(s->selected_file);
    s->selected_file = g_strdup(path);

    char *base = g_path_get_basename(path);
    char *dir = g_path_get_dirname(path);
    char *pkg = suggest_pkg_from_filename(base);
    char *ver = extract_ver_from_filename(base);

    reset_selection_ui(s, base, dir, dir, FALSE);
    gtk_editable_set_text(GTK_EDITABLE(s->pkg_row), pkg);
    gtk_editable_set_text(GTK_EDITABLE(s->ver_row), ver ? ver : "1.0.0");
    gtk_editable_set_text(GTK_EDITABLE(s->desc_row), "");
    gtk_editable_set_text(GTK_EDITABLE(s->cat_row), "");
    ui_convert_update_hint(s, pkg, ver ? ver : "1.0.0");
    ui_convert_inspect_start(s, path);

    g_free(ver); g_free(base); g_free(dir); g_free(pkg);
}

void ui_convert_set_batch(AppState *s, GPtrArray *paths) {
    if (!paths || paths->len == 0) return;
    if (paths->len == 1) {
        ui_convert_set_appimage(s, g_ptr_array_index(paths, 0));
        return;
    }
    if (s->batch_files) g_ptr_array_unref(s->batch_files);
    g_free(s->selected_file);
    s->selected_file = NULL;
    s->batch_files = g_ptr_array_ref(paths);
    s->inspect_gen++;

    char *lbl = g_strdup_printf("%u file .AppImage dipilih (mode batch)", paths->len);
    char *dir = g_path_get_dirname(g_ptr_array_index(paths, 0));
    reset_selection_ui(s, lbl, "Nama & versi paket akan dideteksi otomatis per file", dir, TRUE);
    gtk_editable_set_text(GTK_EDITABLE(s->pkg_row), "(otomatis)");
    gtk_editable_set_text(GTK_EDITABLE(s->ver_row), "(otomatis)");
    g_free(dir);
    g_free(lbl);
}
