#include "ui_convert.h"
#include "ui_common.h"
#include "deb_builder.h"
#include "deb_pkg_mgr.h"
#include "appimage_inspect.h"
#include "pkg_utils.h"

typedef struct {
    AppState *state;
    AppImageMeta *meta;
    guint gen;
} InspectUiUpdate;

typedef struct {
    AppState *state;
    guint gen;
} InspectCtx;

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

static void update_installed_hint(AppState *s, const char *pkg, const char *new_ver) {
    char *old_ver = deb_installed_version(pkg);
    if (!old_ver) return;
    char *msg = (g_strcmp0(old_ver, new_ver) == 0)
        ? g_strdup_printf("Sudah terpasang (v%s)", old_ver)
        : g_strdup_printf("Terpasang v%s → akan update ke v%s", old_ver, new_ver);
    ui_set_status_style(s->status_label, "dim-label");
    gtk_label_set_text(s->status_label, msg);
    g_free(msg);
    g_free(old_ver);
}

static gboolean apply_inspect_update(gpointer data) {
    InspectUiUpdate *u = data;
    AppState *s = u->state;
    if (!s->destroyed && u->gen == s->inspect_gen && u->meta) {
        AppImageMeta *m = u->meta;
        if (m->name && *m->name) gtk_label_set_text(s->file_label, m->name);
        if (m->version && *m->version) {
            char *v = sanitize_ver(m->version);
            gtk_editable_set_text(GTK_EDITABLE(s->ver_row), v);
            update_installed_hint(s, gtk_editable_get_text(GTK_EDITABLE(s->pkg_row)), v);
            g_free(v);
        }
        if (m->comment && *m->comment) {
            gtk_editable_set_text(GTK_EDITABLE(s->desc_row), m->comment);
        }
        if (m->categories && *m->categories) {
            gtk_editable_set_text(GTK_EDITABLE(s->cat_row), m->categories);
        }
        if (m->icon_bytes) {
            GInputStream *stream = g_memory_input_stream_new_from_bytes(m->icon_bytes);
            GdkPixbuf *pb = gdk_pixbuf_new_from_stream_at_scale(stream, 48, 48, TRUE, NULL, NULL);
            if (pb) {
                GdkTexture *tex = gdk_texture_new_for_pixbuf(pb);
                gtk_image_set_from_paintable(s->drop_icon, GDK_PAINTABLE(tex));
                g_object_unref(tex);
                g_object_unref(pb);
            }
            g_object_unref(stream);
        }
    }
    appimage_meta_free(u->meta);
    app_state_unref(s);
    g_free(u);
    return G_SOURCE_REMOVE;
}

static void on_inspect_done(gpointer user_data, AppImageMeta *meta) {
    InspectCtx *ctx = user_data;
    InspectUiUpdate *u = g_new0(InspectUiUpdate, 1);
    u->state = ctx->state;
    u->meta = meta;
    u->gen = ctx->gen;
    g_free(ctx);
    g_idle_add(apply_inspect_update, u);
}

void ui_convert_set_appimage(AppState *s, const char *path) {
    if (!is_appimage_path(path)) {
        ui_set_status_style(s->status_label, "error");
        gtk_label_set_text(s->status_label, "File harus berekstensi .AppImage");
        return;
    }
    g_free(s->selected_file);
    s->selected_file = g_strdup(path);

    char *base = g_path_get_basename(path);
    char *dir = g_path_get_dirname(path);
    char *pkg = suggest_pkg_from_filename(base);
    char *ver = extract_ver_from_filename(base);

    gtk_image_set_from_icon_name(s->drop_icon, "package-x-generic-symbolic");
    gtk_label_set_text(s->file_label, base);
    gtk_label_set_text(s->file_sub, dir);
    gtk_editable_set_text(GTK_EDITABLE(s->pkg_row), pkg);
    gtk_editable_set_text(GTK_EDITABLE(s->ver_row), ver ? ver : "1.0.0");
    gtk_editable_set_text(GTK_EDITABLE(s->desc_row), "");
    gtk_editable_set_text(GTK_EDITABLE(s->cat_row), "");
    if (!s->selected_outdir) {
        adw_action_row_set_subtitle(s->outdir_row, dir);
    }
    gtk_widget_set_sensitive(GTK_WIDGET(s->convert_btn), TRUE);
    ui_set_status_style(s->status_label, "dim-label");
    gtk_label_set_text(s->status_label, "");
    update_installed_hint(s, pkg, ver ? ver : "1.0.0");
    ui_convert_set_log(s, NULL);

    InspectCtx *ctx = g_new0(InspectCtx, 1);
    ctx->state = app_state_ref(s);
    ctx->gen = ++s->inspect_gen;
    deb_builder_inspect(path, on_inspect_done, ctx);

    g_free(ver);
    g_free(base);
    g_free(dir);
    g_free(pkg);
}

static gboolean on_drop(GtkDropTarget *t, const GValue *val, double x, double y, gpointer data) {
    (void)t; (void)x; (void)y;
    if (!G_VALUE_HOLDS(val, G_TYPE_FILE)) return FALSE;
    GFile *f = g_value_get_object(val);
    char *path = g_file_get_path(f);
    if (!path) return FALSE;
    ui_convert_set_appimage((AppState *)data, path);
    g_free(path);
    return TRUE;
}

static void on_file_open_finish(GObject *source, GAsyncResult *res, gpointer data) {
    GFile *f = gtk_file_dialog_open_finish(GTK_FILE_DIALOG(source), res, NULL);
    if (!f) return;
    char *path = g_file_get_path(f);
    if (path) {
        ui_convert_set_appimage((AppState *)data, path);
        g_free(path);
    }
    g_object_unref(f);
}

static void on_pick_file(GtkButton *btn, gpointer data) {
    (void)btn;
    AppState *s = data;
    GtkFileDialog *dlg = gtk_file_dialog_new();
    gtk_file_dialog_set_title(dlg, "Pilih File AppImage");

    GtkFileFilter *filt = gtk_file_filter_new();
    gtk_file_filter_set_name(filt, "AppImage (*.AppImage)");
    gtk_file_filter_add_pattern(filt, "*.AppImage");
    gtk_file_filter_add_pattern(filt, "*.appimage");

    GListStore *filters = g_list_store_new(GTK_TYPE_FILE_FILTER);
    g_list_store_append(filters, filt);
    gtk_file_dialog_set_filters(dlg, G_LIST_MODEL(filters));
    gtk_file_dialog_set_default_filter(dlg, filt);
    gtk_file_dialog_open(dlg, GTK_WINDOW(s->win), NULL, on_file_open_finish, s);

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

static void on_pick_outdir(GtkButton *btn, gpointer data) {
    (void)btn;
    AppState *s = data;
    GtkFileDialog *dlg = gtk_file_dialog_new();
    gtk_file_dialog_set_title(dlg, "Pilih Folder Output .deb");
    gtk_file_dialog_select_folder(dlg, GTK_WINDOW(s->win), NULL, on_outdir_finish, s);
    g_object_unref(dlg);
}

static void on_convert(GtkButton *btn, gpointer data) {
    (void)btn;
    AppState *s = data;
    if (!s->selected_file) return;
    char *pkg = sanitize_pkg(gtk_editable_get_text(GTK_EDITABLE(s->pkg_row)));
    char *ver = sanitize_ver(gtk_editable_get_text(GTK_EDITABLE(s->ver_row)));
    const char *desc = gtk_editable_get_text(GTK_EDITABLE(s->desc_row));
    const char *cats = gtk_editable_get_text(GTK_EDITABLE(s->cat_row));
    gboolean auto_install = gtk_switch_get_active(s->install_switch);

    gtk_editable_set_text(GTK_EDITABLE(s->pkg_row), pkg);
    gtk_editable_set_text(GTK_EDITABLE(s->ver_row), ver);
    ui_convert_set_log(s, NULL);

    DebBuildOpts opts = {
        .appimage = s->selected_file,
        .pkg = pkg,
        .ver = ver,
        .desc = desc,
        .categories = cats,
        .outdir = s->selected_outdir,
        .auto_install = auto_install,
    };
    app_state_ref(s);
    deb_builder_start(&opts, ui_post_status, s);
    g_free(pkg);
    g_free(ver);
}

static GtkWidget *build_drop_zone(AppState *s) {
    s->drop_btn = GTK_BUTTON(gtk_button_new());
    gtk_widget_add_css_class(GTK_WIDGET(s->drop_btn), "card");
    g_signal_connect(s->drop_btn, "clicked", G_CALLBACK(on_pick_file), s);

    GtkWidget *drop_box = gtk_box_new(GTK_ORIENTATION_VERTICAL, 6);
    gtk_widget_set_margin_top(drop_box, 16);
    gtk_widget_set_margin_bottom(drop_box, 16);
    gtk_widget_set_halign(drop_box, GTK_ALIGN_CENTER);

    s->drop_icon = GTK_IMAGE(gtk_image_new_from_icon_name("package-x-generic-symbolic"));
    gtk_image_set_pixel_size(s->drop_icon, 42);
    s->file_label = GTK_LABEL(gtk_label_new("Klik atau Drag & Drop file .AppImage"));
    gtk_widget_add_css_class(GTK_WIDGET(s->file_label), "heading");
    s->file_sub = GTK_LABEL(gtk_label_new("Belum ada file dipilih"));
    gtk_widget_add_css_class(GTK_WIDGET(s->file_sub), "dim-label");
    gtk_label_set_ellipsize(s->file_sub, PANGO_ELLIPSIZE_END);
    gtk_label_set_max_width_chars(s->file_sub, 40);

    gtk_box_append(GTK_BOX(drop_box), GTK_WIDGET(s->drop_icon));
    gtk_box_append(GTK_BOX(drop_box), GTK_WIDGET(s->file_label));
    gtk_box_append(GTK_BOX(drop_box), GTK_WIDGET(s->file_sub));
    gtk_button_set_child(s->drop_btn, drop_box);

    GtkDropTarget *dt = gtk_drop_target_new(G_TYPE_FILE, GDK_ACTION_COPY);
    g_signal_connect(dt, "drop", G_CALLBACK(on_drop), s);
    gtk_widget_add_controller(GTK_WIDGET(s->drop_btn), GTK_EVENT_CONTROLLER(dt));

    return GTK_WIDGET(s->drop_btn);
}

static GtkWidget *build_options_group(AppState *s) {
    GtkWidget *group = adw_preferences_group_new();
    s->pkg_row = ADW_ENTRY_ROW(adw_entry_row_new());
    adw_preferences_row_set_title(ADW_PREFERENCES_ROW(s->pkg_row), "Nama Paket");
    s->ver_row = ADW_ENTRY_ROW(adw_entry_row_new());
    adw_preferences_row_set_title(ADW_PREFERENCES_ROW(s->ver_row), "Versi");
    gtk_editable_set_text(GTK_EDITABLE(s->ver_row), "1.0.0");

    GtkWidget *adv = adw_expander_row_new();
    adw_preferences_row_set_title(ADW_PREFERENCES_ROW(adv), "Opsi Lanjutan");
    s->desc_row = ADW_ENTRY_ROW(adw_entry_row_new());
    adw_preferences_row_set_title(ADW_PREFERENCES_ROW(s->desc_row), "Deskripsi");
    s->cat_row = ADW_ENTRY_ROW(adw_entry_row_new());
    adw_preferences_row_set_title(ADW_PREFERENCES_ROW(s->cat_row), "Categories (.desktop)");

    s->outdir_row = ADW_ACTION_ROW(adw_action_row_new());
    adw_preferences_row_set_title(ADW_PREFERENCES_ROW(s->outdir_row), "Folder Output .deb");
    adw_action_row_set_subtitle(s->outdir_row, "Sama dengan folder AppImage");
    GtkWidget *dir_btn = gtk_button_new_from_icon_name("folder-open-symbolic");
    gtk_widget_set_valign(dir_btn, GTK_ALIGN_CENTER);
    g_signal_connect(dir_btn, "clicked", G_CALLBACK(on_pick_outdir), s);
    adw_action_row_add_suffix(s->outdir_row, dir_btn);

    adw_expander_row_add_row(ADW_EXPANDER_ROW(adv), GTK_WIDGET(s->desc_row));
    adw_expander_row_add_row(ADW_EXPANDER_ROW(adv), GTK_WIDGET(s->cat_row));
    adw_expander_row_add_row(ADW_EXPANDER_ROW(adv), GTK_WIDGET(s->outdir_row));

    GtkWidget *install_row = adw_action_row_new();
    adw_preferences_row_set_title(ADW_PREFERENCES_ROW(install_row), "Langsung Install via apt");
    adw_action_row_set_subtitle(ADW_ACTION_ROW(install_row), "Otomatis jalankan pkexec dpkg -i");
    s->install_switch = GTK_SWITCH(gtk_switch_new());
    gtk_switch_set_active(s->install_switch, TRUE);
    gtk_widget_set_valign(GTK_WIDGET(s->install_switch), GTK_ALIGN_CENTER);
    adw_action_row_add_suffix(ADW_ACTION_ROW(install_row), GTK_WIDGET(s->install_switch));
    adw_action_row_set_activatable_widget(ADW_ACTION_ROW(install_row), GTK_WIDGET(s->install_switch));

    adw_preferences_group_add(ADW_PREFERENCES_GROUP(group), GTK_WIDGET(s->pkg_row));
    adw_preferences_group_add(ADW_PREFERENCES_GROUP(group), GTK_WIDGET(s->ver_row));
    adw_preferences_group_add(ADW_PREFERENCES_GROUP(group), adv);
    adw_preferences_group_add(ADW_PREFERENCES_GROUP(group), install_row);
    return group;
}

GtkWidget *ui_convert_build_page(AppState *s) {
    GtkWidget *scroll = gtk_scrolled_window_new();
    gtk_scrolled_window_set_policy(GTK_SCROLLED_WINDOW(scroll), GTK_POLICY_NEVER, GTK_POLICY_AUTOMATIC);

    GtkWidget *content = gtk_box_new(GTK_ORIENTATION_VERTICAL, 16);
    gtk_widget_set_margin_top(content, 18);
    gtk_widget_set_margin_bottom(content, 18);
    gtk_widget_set_margin_start(content, 20);
    gtk_widget_set_margin_end(content, 20);
    gtk_scrolled_window_set_child(GTK_SCROLLED_WINDOW(scroll), content);

    gtk_box_append(GTK_BOX(content), build_drop_zone(s));
    gtk_box_append(GTK_BOX(content), build_options_group(s));

    s->log_expander = GTK_EXPANDER(gtk_expander_new("Detail Log"));
    gtk_widget_set_visible(GTK_WIDGET(s->log_expander), FALSE);
    GtkWidget *log_scroll = gtk_scrolled_window_new();
    gtk_widget_set_size_request(log_scroll, -1, 120);
    s->log_view = GTK_TEXT_VIEW(gtk_text_view_new());
    gtk_text_view_set_editable(s->log_view, FALSE);
    gtk_text_view_set_monospace(s->log_view, TRUE);
    gtk_text_view_set_wrap_mode(s->log_view, GTK_WRAP_WORD_CHAR);
    gtk_scrolled_window_set_child(GTK_SCROLLED_WINDOW(log_scroll), GTK_WIDGET(s->log_view));
    gtk_expander_set_child(s->log_expander, log_scroll);

    s->convert_btn = GTK_BUTTON(gtk_button_new_with_label("Convert ke .deb"));
    gtk_widget_set_sensitive(GTK_WIDGET(s->convert_btn), FALSE);
    gtk_widget_add_css_class(GTK_WIDGET(s->convert_btn), "suggested-action");
    gtk_widget_add_css_class(GTK_WIDGET(s->convert_btn), "pill");
    gtk_widget_set_size_request(GTK_WIDGET(s->convert_btn), -1, 40);
    g_signal_connect(s->convert_btn, "clicked", G_CALLBACK(on_convert), s);

    gtk_box_append(GTK_BOX(content), GTK_WIDGET(s->log_expander));
    gtk_box_append(GTK_BOX(content), GTK_WIDGET(s->convert_btn));
    return scroll;
}
