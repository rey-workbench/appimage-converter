#include "ui_installed.h"
#include "ui_common.h"
#include "ui_convert.h"
#include "deb_pkg_mgr.h"
#include "pkg_utils.h"

typedef struct { AppState *state; char *pkg; } UpdPickCtx;

static void on_upd_pick_done(GObject *src, GAsyncResult *res, gpointer data) {
    UpdPickCtx *c = data;
    GFile *f = gtk_file_dialog_open_finish(GTK_FILE_DIALOG(src), res, NULL);
    if (f) {
        char *path = g_file_get_path(f);
        if (path && is_appimage_path(path)) {
            ui_convert_set_appimage(c->state, path);
            gtk_editable_set_text(GTK_EDITABLE(c->state->pkg_row), c->pkg);
            adw_view_stack_set_visible_child_name(c->state->stack, "convert");
        }
        g_free(path); g_object_unref(f);
    }
    app_state_unref(c->state); g_free(c->pkg); g_free(c);
}

void ui_installed_pick_update(AppState *s, const char *pkg) {
    GtkFileDialog *dlg = gtk_file_dialog_new();
    gtk_file_dialog_set_title(dlg, "Select New AppImage for Update");
    GtkFileFilter *filt = gtk_file_filter_new();
    gtk_file_filter_set_name(filt, "AppImage (*.AppImage)");
    gtk_file_filter_add_pattern(filt, "*.AppImage"); gtk_file_filter_add_pattern(filt, "*.appimage");
    GListStore *filters = g_list_store_new(GTK_TYPE_FILE_FILTER);
    g_list_store_append(filters, filt);
    gtk_file_dialog_set_filters(dlg, G_LIST_MODEL(filters));
    UpdPickCtx *c = g_new0(UpdPickCtx, 1);
    c->state = app_state_ref(s); c->pkg = g_strdup(pkg);
    gtk_file_dialog_open(dlg, GTK_WINDOW(s->win), NULL, on_upd_pick_done, c);
    g_object_unref(filt); g_object_unref(filters); g_object_unref(dlg);
}

void ui_installed_refresh(AppState *s) {
    GtkWidget *child = gtk_widget_get_first_child(GTK_WIDGET(s->installed_list));
    while (child) {
        GtkWidget *next = gtk_widget_get_next_sibling(child);
        gtk_list_box_remove(s->installed_list, child);
        child = next;
    }
    GPtrArray *pkgs = deb_list_installed();
    gtk_widget_set_visible(s->installed_empty, pkgs->len == 0);
    gtk_widget_set_visible(GTK_WIDGET(s->installed_list), pkgs->len > 0);
    for (guint i = 0; i < pkgs->len; i++) {
        InstalledPkg *p = g_ptr_array_index(pkgs, i);
        GtkWidget *row = adw_action_row_new();
        adw_preferences_row_set_title(ADW_PREFERENCES_ROW(row), p->pkg);
        if (p->size_kb > 0) {
            char *sz = g_format_size(p->size_kb * 1024);
            char *sub = g_strdup_printf("%s • %s", p->ver, sz);
            adw_action_row_set_subtitle(ADW_ACTION_ROW(row), sub);
            g_free(sub);
            g_free(sz);
        } else {
            adw_action_row_set_subtitle(ADW_ACTION_ROW(row), p->ver);
        }
        ui_installed_add_row_actions(s, row, p->pkg);
        gtk_list_box_append(s->installed_list, row);
    }
    g_ptr_array_unref(pkgs);
}

static void on_refresh_clicked(GtkButton *btn, gpointer data) {
    (void)btn;
    ui_installed_refresh((AppState *)data);
}

GtkWidget *ui_installed_build_page(AppState *s) {
    GtkWidget *clamp = adw_clamp_new();
    adw_clamp_set_maximum_size(ADW_CLAMP(clamp), 540);
    GtkWidget *box = gtk_box_new(GTK_ORIENTATION_VERTICAL, 12);
    gtk_widget_set_margin_top(box, 16); gtk_widget_set_margin_bottom(box, 16);
    gtk_widget_set_margin_start(box, 16); gtk_widget_set_margin_end(box, 16);
    adw_clamp_set_child(ADW_CLAMP(clamp), box);

    GtkWidget *top = gtk_box_new(GTK_ORIENTATION_HORIZONTAL, 8);
    GtkWidget *lbl = gtk_label_new("Installed .deb packages built by appimage2deb");
    gtk_widget_set_hexpand(lbl, TRUE); gtk_label_set_xalign(GTK_LABEL(lbl), 0.0);
    gtk_widget_add_css_class(lbl, "dim-label");
    GtkWidget *ref_btn = gtk_button_new_from_icon_name("view-refresh-symbolic");
    gtk_widget_add_css_class(ref_btn, "flat");
    gtk_widget_set_tooltip_text(ref_btn, "Refresh");
    g_signal_connect(ref_btn, "clicked", G_CALLBACK(on_refresh_clicked), s);
    gtk_box_append(GTK_BOX(top), lbl); gtk_box_append(GTK_BOX(top), ref_btn);
    gtk_box_append(GTK_BOX(box), top);

    AdwStatusPage *sp = ADW_STATUS_PAGE(adw_status_page_new());
    adw_status_page_set_icon_name(sp, "package-x-generic-symbolic");
    adw_status_page_set_title(sp, "No Packages Installed");
    adw_status_page_set_description(sp, "Converted AppImage packages will appear here.");
    gtk_widget_set_vexpand(GTK_WIDGET(sp), TRUE);
    s->installed_empty = GTK_WIDGET(sp);
    gtk_box_append(GTK_BOX(box), s->installed_empty);

    GtkWidget *scroll = gtk_scrolled_window_new();
    gtk_widget_set_vexpand(scroll, TRUE);
    s->installed_list = GTK_LIST_BOX(gtk_list_box_new());
    gtk_widget_add_css_class(GTK_WIDGET(s->installed_list), "boxed-list");
    gtk_widget_set_valign(GTK_WIDGET(s->installed_list), GTK_ALIGN_START);
    gtk_list_box_set_selection_mode(s->installed_list, GTK_SELECTION_NONE);
    gtk_scrolled_window_set_child(GTK_SCROLLED_WINDOW(scroll), GTK_WIDGET(s->installed_list));
    gtk_box_append(GTK_BOX(box), scroll);

    ui_installed_refresh(s);
    return clamp;
}
