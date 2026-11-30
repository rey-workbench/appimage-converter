#include "ui.h"
#include "app_state.h"
#include "ui_common.h"
#include "ui_convert.h"
#include "ui_installed.h"
#include "ui_update.h"
#include "ui_watch_dlg.h"

static gboolean is_default_appimage_handler(void) {
    char *argv[] = {"xdg-mime", "query", "default", "application/x-appimage", NULL}, *out = NULL;
    gboolean ok = g_spawn_sync(NULL, argv, NULL, G_SPAWN_SEARCH_PATH | G_SPAWN_STDERR_TO_DEV_NULL,
        NULL, NULL, &out, NULL, NULL, NULL) && out && g_str_has_prefix(g_strstrip(out), "local.appimage2deb.gui.desktop");
    g_free(out); return ok;
}

static void on_set_default_mime(AdwBanner *banner, gpointer data) {
    (void)data;
    char *argv[] = {"xdg-mime", "default", "local.appimage2deb.gui.desktop",
        "application/x-appimage", "application/vnd.appimage", NULL};
    if (g_spawn_sync(NULL, argv, NULL, G_SPAWN_SEARCH_PATH | G_SPAWN_STDERR_TO_DEV_NULL, NULL, NULL, NULL, NULL, NULL, NULL))
        adw_banner_set_revealed(banner, FALSE);
}

static void on_win_destroy(GtkWidget *w, gpointer data) {
    (void)w; AppState *s = data; s->destroyed = TRUE; ui_stop_pulse(s); app_state_unref(s);
}

static AppState *create_window(GtkApplication *app) {
    AppState *s = g_new0(AppState, 1); s->ref_count = 1;
    s->win = ADW_APPLICATION_WINDOW(adw_application_window_new(app));
    g_object_set_data(G_OBJECT(s->win), "app-state", s);
    gtk_window_set_title(GTK_WINDOW(s->win), "AppImage to DEB");
    gtk_window_set_default_icon_name("appimage2deb");
    gtk_window_set_default_size(GTK_WINDOW(s->win), 480, 560);
    g_signal_connect(s->win, "destroy", G_CALLBACK(on_win_destroy), s);
    GtkWidget *tv = adw_toolbar_view_new();
    adw_application_window_set_content(s->win, tv);

    s->stack = ADW_VIEW_STACK(adw_view_stack_new());
    adw_view_stack_add_titled_with_icon(s->stack, ui_convert_build_page(s), "convert", "Convert", "document-save-symbolic");
    adw_view_stack_add_titled_with_icon(s->stack, ui_installed_build_page(s), "installed", "Installed", "application-x-executable-symbolic");

    GtkWidget *header = adw_header_bar_new();
    AdwViewSwitcher *sw = ADW_VIEW_SWITCHER(adw_view_switcher_new());
    adw_view_switcher_set_stack(sw, s->stack); adw_view_switcher_set_policy(sw, ADW_VIEW_SWITCHER_POLICY_WIDE);
    adw_header_bar_set_title_widget(ADW_HEADER_BAR(header), GTK_WIDGET(sw));
    GtkWidget *wbtn = gtk_button_new_from_icon_name("folder-saved-search-symbolic");
    gtk_widget_set_tooltip_text(wbtn, "Auto-Watch Folders");
    g_signal_connect(wbtn, "clicked", G_CALLBACK(ui_watch_open_dialog), s);
    adw_header_bar_pack_start(ADW_HEADER_BAR(header), wbtn);
    GtkWidget *ubtn = gtk_button_new_from_icon_name("software-update-available-symbolic");
    gtk_widget_set_tooltip_text(ubtn, "Check for Updates");
    g_signal_connect(ubtn, "clicked", G_CALLBACK(ui_update_check), s);
    adw_header_bar_pack_end(ADW_HEADER_BAR(header), ubtn);

    AdwBanner *banner = ADW_BANNER(adw_banner_new("Not set as default .AppImage handler"));
    adw_banner_set_button_label(banner, "Set as Default");
    adw_banner_set_revealed(banner, !is_default_appimage_handler());
    g_signal_connect(banner, "button-clicked", G_CALLBACK(on_set_default_mime), NULL);

    GtkWidget *footer = gtk_box_new(GTK_ORIENTATION_VERTICAL, 6);
    gtk_widget_set_margin_start(footer, 20); gtk_widget_set_margin_end(footer, 20);
    gtk_widget_set_margin_top(footer, 6); gtk_widget_set_margin_bottom(footer, 10);
    s->progress = GTK_PROGRESS_BAR(gtk_progress_bar_new()); gtk_widget_set_visible(GTK_WIDGET(s->progress), FALSE);
    s->status_label = GTK_LABEL(gtk_label_new(""));
    gtk_label_set_xalign(s->status_label, 0.0); gtk_label_set_wrap(s->status_label, TRUE);
    gtk_widget_add_css_class(GTK_WIDGET(s->status_label), "dim-label");
    gtk_box_append(GTK_BOX(footer), GTK_WIDGET(s->progress)); gtk_box_append(GTK_BOX(footer), GTK_WIDGET(s->status_label));
    adw_toolbar_view_add_top_bar(ADW_TOOLBAR_VIEW(tv), header);
    adw_toolbar_view_add_top_bar(ADW_TOOLBAR_VIEW(tv), GTK_WIDGET(banner));
    adw_toolbar_view_set_content(ADW_TOOLBAR_VIEW(tv), GTK_WIDGET(s->stack));
    adw_toolbar_view_add_bottom_bar(ADW_TOOLBAR_VIEW(tv), footer);
    gtk_window_present(GTK_WINDOW(s->win));
    return s;
}

void ui_activate(GtkApplication *app, gpointer user_data) {
    (void)user_data;
    GtkWindow *win = gtk_application_get_active_window(app);
    if (win) {
        gtk_window_present(win);
        return;
    }
    create_window(app);
}

void ui_open(GApplication *app, GFile **files, gint n_files, const gchar *hint, gpointer user_data) {
    (void)hint; (void)user_data;
    GtkWindow *win = gtk_application_get_active_window(GTK_APPLICATION(app));
    AppState *s = win ? g_object_get_data(G_OBJECT(win), "app-state") : create_window(GTK_APPLICATION(app));
    if (n_files > 0 && s) {
        char *path = g_file_get_path(files[0]);
        if (path) {
            ui_convert_set_appimage(s, path);
            g_free(path);
        }
    }
}
