#include "ui_convert.h"
#include "ui_common.h"
#include "pkg_utils.h"

gboolean ui_convert_on_drop(GtkDropTarget *t, const GValue *val, double x, double y, gpointer data) {
    (void)t; (void)x; (void)y;
    AppState *s = data;
    if (G_VALUE_HOLDS(val, GDK_TYPE_FILE_LIST)) {
        GdkFileList *fl = g_value_get_boxed(val);
        GSList *files = gdk_file_list_get_files(fl);
        GPtrArray *paths = g_ptr_array_new_with_free_func(g_free);
        for (GSList *l = files; l; l = l->next) {
            char *p = g_file_get_path(G_FILE(l->data));
            if (p && is_appimage_path(p)) g_ptr_array_add(paths, p);
            else g_free(p);
        }
        g_slist_free(files);
        if (paths->len == 0) {
            ui_set_status_style(s->status_label, "error");
            gtk_label_set_text(s->status_label, "File must have .AppImage extension");
        } else {
            ui_convert_set_batch(s, paths);
        }
        g_ptr_array_unref(paths);
        return TRUE;
    }
    if (G_VALUE_HOLDS(val, G_TYPE_FILE)) {
        char *path = g_file_get_path(g_value_get_object(val));
        if (!path) return FALSE;
        ui_convert_set_appimage(s, path);
        g_free(path);
        return TRUE;
    }
    return FALSE;
}

static void on_file_open_finish(GObject *source, GAsyncResult *res, gpointer data) {
    GListModel *files = gtk_file_dialog_open_multiple_finish(GTK_FILE_DIALOG(source), res, NULL);
    if (!files) return;
    AppState *s = data;
    GPtrArray *paths = g_ptr_array_new_with_free_func(g_free);
    guint n = g_list_model_get_n_items(files);
    for (guint i = 0; i < n; i++) {
        GFile *f = g_list_model_get_item(files, i);
        char *p = g_file_get_path(f);
        if (p && is_appimage_path(p)) g_ptr_array_add(paths, p);
        else g_free(p);
        g_object_unref(f);
    }
    g_object_unref(files);
    if (paths->len > 0) ui_convert_set_batch(s, paths);
    g_ptr_array_unref(paths);
}

void ui_convert_on_pick_file(GtkButton *btn, gpointer data) {
    (void)btn;
    AppState *s = data;
    GtkFileDialog *dlg = gtk_file_dialog_new();
    gtk_file_dialog_set_title(dlg, "Select AppImage File(s)");
    GtkFileFilter *filt = gtk_file_filter_new();
    gtk_file_filter_set_name(filt, "AppImage (*.AppImage)");
    gtk_file_filter_add_pattern(filt, "*.AppImage");
    gtk_file_filter_add_pattern(filt, "*.appimage");
    GListStore *filters = g_list_store_new(GTK_TYPE_FILE_FILTER);
    g_list_store_append(filters, filt);
    gtk_file_dialog_set_filters(dlg, G_LIST_MODEL(filters));
    gtk_file_dialog_set_default_filter(dlg, filt);
    gtk_file_dialog_open_multiple(dlg, GTK_WINDOW(s->win), NULL, on_file_open_finish, s);
    g_object_unref(filt);
    g_object_unref(filters);
    g_object_unref(dlg);
}

static void on_outdir_finish(GObject *source, GAsyncResult *res, gpointer data) {
    AppState *s = data;
    GFile *f = gtk_file_dialog_select_folder_finish(GTK_FILE_DIALOG(source), res, NULL);
    if (!f) return;
    char *path = g_file_get_path(f);
    if (path) {
        g_free(s->selected_outdir);
        s->selected_outdir = path;
        adw_action_row_set_subtitle(s->outdir_row, path);
    }
    g_object_unref(f);
}

void ui_convert_on_pick_outdir(GtkButton *btn, gpointer data) {
    (void)btn;
    AppState *s = data;
    GtkFileDialog *dlg = gtk_file_dialog_new();
    gtk_file_dialog_set_title(dlg, "Select Output .deb Folder");
    gtk_file_dialog_select_folder(dlg, GTK_WINDOW(s->win), NULL, on_outdir_finish, s);
    g_object_unref(dlg);
}
