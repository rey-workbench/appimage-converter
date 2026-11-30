#include "ui_installed.h"
#include "ui_common.h"
#include "deb_pkg_mgr.h"

typedef struct {
    AppState *state;
    char *pkg;
} UninstallBtnCtx;

static void on_uninstall_ctx_free(gpointer data, GClosure *closure) {
    (void)closure;
    UninstallBtnCtx *c = data;
    g_free(c->pkg);
    g_free(c);
}

static void on_uninstall_clicked(GtkButton *btn, gpointer data) {
    (void)btn;
    UninstallBtnCtx *c = data;
    app_state_ref(c->state);
    deb_uninstall_start(c->pkg, ui_post_status, c->state);
}

void ui_installed_refresh(AppState *s) {
    GtkWidget *child = gtk_widget_get_first_child(GTK_WIDGET(s->installed_list));
    while (child) {
        GtkWidget *next = gtk_widget_get_next_sibling(child);
        gtk_list_box_remove(s->installed_list, child);
        child = next;
    }
    GPtrArray *pkgs = deb_list_installed();
    gtk_widget_set_visible(GTK_WIDGET(s->installed_empty), pkgs->len == 0);
    for (guint i = 0; i < pkgs->len; i++) {
        InstalledPkg *p = g_ptr_array_index(pkgs, i);
        GtkWidget *row = adw_action_row_new();
        adw_preferences_row_set_title(ADW_PREFERENCES_ROW(row), p->pkg);
        adw_action_row_set_subtitle(ADW_ACTION_ROW(row), p->ver);

        GtkWidget *rm_btn = gtk_button_new_with_label("Hapus");
        gtk_widget_add_css_class(rm_btn, "destructive-action");
        gtk_widget_set_valign(rm_btn, GTK_ALIGN_CENTER);
        UninstallBtnCtx *ctx = g_new0(UninstallBtnCtx, 1);
        ctx->state = s;
        ctx->pkg = g_strdup(p->pkg);
        g_signal_connect_data(rm_btn, "clicked", G_CALLBACK(on_uninstall_clicked),
                              ctx, on_uninstall_ctx_free, 0);
        adw_action_row_add_suffix(ADW_ACTION_ROW(row), rm_btn);
        gtk_list_box_append(s->installed_list, row);
    }
    g_ptr_array_unref(pkgs);
}

static void on_refresh_clicked(GtkButton *btn, gpointer data) {
    (void)btn;
    ui_installed_refresh((AppState *)data);
}

GtkWidget *ui_installed_build_page(AppState *s) {
    GtkWidget *box = gtk_box_new(GTK_ORIENTATION_VERTICAL, 12);
    gtk_widget_set_margin_top(box, 16);
    gtk_widget_set_margin_bottom(box, 16);
    gtk_widget_set_margin_start(box, 20);
    gtk_widget_set_margin_end(box, 20);

    GtkWidget *top = gtk_box_new(GTK_ORIENTATION_HORIZONTAL, 8);
    GtkWidget *lbl = gtk_label_new("Paket .deb buatan app2deb yang terpasang");
    gtk_widget_set_hexpand(lbl, TRUE);
    gtk_label_set_xalign(GTK_LABEL(lbl), 0.0);
    gtk_widget_add_css_class(lbl, "dim-label");
    GtkWidget *ref_btn = gtk_button_new_from_icon_name("view-refresh-symbolic");
    g_signal_connect(ref_btn, "clicked", G_CALLBACK(on_refresh_clicked), s);
    gtk_box_append(GTK_BOX(top), lbl);
    gtk_box_append(GTK_BOX(top), ref_btn);
    gtk_box_append(GTK_BOX(box), top);

    s->installed_empty = GTK_LABEL(gtk_label_new("Belum ada paket terpasang."));
    gtk_widget_add_css_class(GTK_WIDGET(s->installed_empty), "dim-label");
    gtk_box_append(GTK_BOX(box), GTK_WIDGET(s->installed_empty));

    GtkWidget *scroll = gtk_scrolled_window_new();
    gtk_widget_set_vexpand(scroll, TRUE);
    s->installed_list = GTK_LIST_BOX(gtk_list_box_new());
    gtk_widget_add_css_class(GTK_WIDGET(s->installed_list), "boxed-list");
    gtk_list_box_set_selection_mode(s->installed_list, GTK_SELECTION_NONE);
    gtk_scrolled_window_set_child(GTK_SCROLLED_WINDOW(scroll), GTK_WIDGET(s->installed_list));
    gtk_box_append(GTK_BOX(box), scroll);

    ui_installed_refresh(s);
    return box;
}
