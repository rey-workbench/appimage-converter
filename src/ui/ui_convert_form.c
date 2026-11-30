#include "ui_convert.h"

static GtkWidget *build_drop_zone(AppState *s) {
    s->drop_btn = GTK_BUTTON(gtk_button_new());
    gtk_widget_add_css_class(GTK_WIDGET(s->drop_btn), "card");
    g_signal_connect(s->drop_btn, "clicked", G_CALLBACK(ui_convert_on_pick_file), s);

    GtkWidget *box = gtk_box_new(GTK_ORIENTATION_VERTICAL, 6);
    gtk_widget_set_margin_top(box, 16); gtk_widget_set_margin_bottom(box, 16);
    gtk_widget_set_halign(box, GTK_ALIGN_CENTER);
    s->drop_icon = GTK_IMAGE(gtk_image_new_from_icon_name("package-x-generic-symbolic"));
    gtk_image_set_pixel_size(s->drop_icon, 42);
    s->file_label = GTK_LABEL(gtk_label_new("Klik atau Drag & Drop file .AppImage"));
    gtk_widget_add_css_class(GTK_WIDGET(s->file_label), "heading");
    s->file_sub = GTK_LABEL(gtk_label_new("Belum ada file dipilih"));
    gtk_widget_add_css_class(GTK_WIDGET(s->file_sub), "dim-label");
    gtk_label_set_ellipsize(s->file_sub, PANGO_ELLIPSIZE_END); gtk_label_set_max_width_chars(s->file_sub, 40);

    GtkWidget *items[] = {GTK_WIDGET(s->drop_icon), GTK_WIDGET(s->file_label), GTK_WIDGET(s->file_sub)};
    for (guint i = 0; i < 3; i++) gtk_box_append(GTK_BOX(box), items[i]);
    gtk_button_set_child(s->drop_btn, box);
    GtkDropTarget *dt = gtk_drop_target_new(G_TYPE_INVALID, GDK_ACTION_COPY);
    GType types[] = {GDK_TYPE_FILE_LIST, G_TYPE_FILE};
    gtk_drop_target_set_gtypes(dt, types, 2);
    g_signal_connect(dt, "drop", G_CALLBACK(ui_convert_on_drop), s);
    gtk_widget_add_controller(GTK_WIDGET(s->drop_btn), GTK_EVENT_CONTROLLER(dt));
    return GTK_WIDGET(s->drop_btn);
}

static AdwEntryRow *make_entry_row(const char *title) {
    AdwEntryRow *row = ADW_ENTRY_ROW(adw_entry_row_new());
    adw_preferences_row_set_title(ADW_PREFERENCES_ROW(row), title);
    return row;
}

static GtkWidget *build_options_group(AppState *s) {
    GtkWidget *group = adw_preferences_group_new();
    s->pkg_row = make_entry_row("Nama Paket");
    s->ver_row = make_entry_row("Versi");
    gtk_editable_set_text(GTK_EDITABLE(s->ver_row), "1.0.0");

    GtkWidget *adv = adw_expander_row_new();
    adw_preferences_row_set_title(ADW_PREFERENCES_ROW(adv), "Opsi Lanjutan");
    s->desc_row = make_entry_row("Deskripsi");
    s->cat_row = make_entry_row("Categories (.desktop)");

    s->outdir_row = ADW_ACTION_ROW(adw_action_row_new());
    adw_preferences_row_set_title(ADW_PREFERENCES_ROW(s->outdir_row), "Folder Output .deb");
    adw_action_row_set_subtitle(s->outdir_row, "Sama dengan folder AppImage");
    GtkWidget *dir_btn = gtk_button_new_from_icon_name("folder-open-symbolic");
    gtk_widget_set_valign(dir_btn, GTK_ALIGN_CENTER);
    g_signal_connect(dir_btn, "clicked", G_CALLBACK(ui_convert_on_pick_outdir), s);
    adw_action_row_add_suffix(s->outdir_row, dir_btn);

    GtkWidget *adv_rows[] = {GTK_WIDGET(s->desc_row), GTK_WIDGET(s->cat_row), GTK_WIDGET(s->outdir_row)};
    for (guint i = 0; i < 3; i++) adw_expander_row_add_row(ADW_EXPANDER_ROW(adv), adv_rows[i]);

    GtkWidget *install_row = adw_action_row_new();
    adw_preferences_row_set_title(ADW_PREFERENCES_ROW(install_row), "Langsung Install via apt");
    adw_action_row_set_subtitle(ADW_ACTION_ROW(install_row), "Otomatis jalankan pkexec dpkg -i");
    s->install_switch = GTK_SWITCH(gtk_switch_new());
    gtk_switch_set_active(s->install_switch, TRUE);
    gtk_widget_set_valign(GTK_WIDGET(s->install_switch), GTK_ALIGN_CENTER);
    adw_action_row_add_suffix(ADW_ACTION_ROW(install_row), GTK_WIDGET(s->install_switch));
    adw_action_row_set_activatable_widget(ADW_ACTION_ROW(install_row), GTK_WIDGET(s->install_switch));

    GtkWidget *rows[] = {GTK_WIDGET(s->pkg_row), GTK_WIDGET(s->ver_row), adv, install_row};
    for (guint i = 0; i < 4; i++) adw_preferences_group_add(ADW_PREFERENCES_GROUP(group), rows[i]);
    return group;
}

GtkWidget *ui_convert_build_page(AppState *s) {
    GtkWidget *scroll = gtk_scrolled_window_new();
    gtk_scrolled_window_set_policy(GTK_SCROLLED_WINDOW(scroll), GTK_POLICY_NEVER, GTK_POLICY_AUTOMATIC);
    GtkWidget *content = gtk_box_new(GTK_ORIENTATION_VERTICAL, 16);
    gtk_widget_set_margin_top(content, 18); gtk_widget_set_margin_bottom(content, 18);
    gtk_widget_set_margin_start(content, 20); gtk_widget_set_margin_end(content, 20);
    gtk_scrolled_window_set_child(GTK_SCROLLED_WINDOW(scroll), content);

    s->log_expander = GTK_EXPANDER(gtk_expander_new("Detail Log"));
    gtk_widget_set_visible(GTK_WIDGET(s->log_expander), FALSE);
    GtkWidget *log_scroll = gtk_scrolled_window_new();
    gtk_widget_set_size_request(log_scroll, -1, 120);
    s->log_view = GTK_TEXT_VIEW(gtk_text_view_new());
    gtk_text_view_set_editable(s->log_view, FALSE); gtk_text_view_set_monospace(s->log_view, TRUE);
    gtk_text_view_set_wrap_mode(s->log_view, GTK_WRAP_WORD_CHAR);
    gtk_scrolled_window_set_child(GTK_SCROLLED_WINDOW(log_scroll), GTK_WIDGET(s->log_view));
    gtk_expander_set_child(s->log_expander, log_scroll);

    s->convert_btn = GTK_BUTTON(gtk_button_new_with_label("Convert ke .deb"));
    gtk_widget_set_sensitive(GTK_WIDGET(s->convert_btn), FALSE);
    gtk_widget_add_css_class(GTK_WIDGET(s->convert_btn), "suggested-action");
    gtk_widget_add_css_class(GTK_WIDGET(s->convert_btn), "pill");
    gtk_widget_set_size_request(GTK_WIDGET(s->convert_btn), -1, 40);
    g_signal_connect(s->convert_btn, "clicked", G_CALLBACK(ui_convert_on_run), s);
    GtkWidget *items[] = {build_drop_zone(s), build_options_group(s), GTK_WIDGET(s->log_expander), GTK_WIDGET(s->convert_btn)};
    for (guint i = 0; i < 4; i++) gtk_box_append(GTK_BOX(content), items[i]);
    return scroll;
}
