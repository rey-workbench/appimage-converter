#include "ui_common.h"
#include "ui_convert.h"
#include "ui_installed.h"

typedef struct {
    AppState *state;
    gboolean busy;
    char *text;
    double fraction;
    char *log_text;
} UiUpdate;

AppState *app_state_ref(AppState *s) {
    g_atomic_int_inc(&s->ref_count);
    return s;
}

void app_state_unref(AppState *s) {
    if (g_atomic_int_dec_and_test(&s->ref_count)) {
        g_free(s->selected_file);
        if (s->batch_files) g_ptr_array_unref(s->batch_files);
        g_free(s->selected_outdir);
        g_free(s);
    }
}

void ui_stop_pulse(AppState *s) {
    if (s->pulse_timer_id) {
        g_source_remove(s->pulse_timer_id);
        s->pulse_timer_id = 0;
    }
}

static gboolean on_pulse_tick(gpointer data) {
    AppState *s = data;
    if (s->destroyed) {
        s->pulse_timer_id = 0;
        return G_SOURCE_REMOVE;
    }
    gtk_progress_bar_pulse(s->progress);
    return G_SOURCE_CONTINUE;
}

void ui_set_status_style(GtkLabel *lbl, const char *cls) {
    GtkWidget *w = GTK_WIDGET(lbl);
    gtk_widget_remove_css_class(w, "dim-label");
    gtk_widget_remove_css_class(w, "error");
    gtk_widget_remove_css_class(w, "success");
    gtk_widget_add_css_class(w, cls);
}

static void ui_update_free(gpointer data) {
    UiUpdate *u = data;
    app_state_unref(u->state);
    g_free(u->text);
    g_free(u->log_text);
    g_free(u);
}

static gboolean apply_ui_update(gpointer data) {
    UiUpdate *u = data;
    AppState *s = u->state;
    if (!s->destroyed) {
        gboolean multi = s->batch_files && s->batch_files->len > 1;
        gtk_widget_set_sensitive(GTK_WIDGET(s->drop_btn), !u->busy);
        gtk_widget_set_sensitive(GTK_WIDGET(s->pkg_row), !u->busy && !multi);
        gtk_widget_set_sensitive(GTK_WIDGET(s->ver_row), !u->busy && !multi);
        gtk_widget_set_sensitive(GTK_WIDGET(s->desc_row), !u->busy);
        gtk_widget_set_sensitive(GTK_WIDGET(s->cat_row), !u->busy);
        gtk_widget_set_sensitive(GTK_WIDGET(s->outdir_row), !u->busy);
        gtk_widget_set_sensitive(GTK_WIDGET(s->install_switch), !u->busy);
        gtk_widget_set_sensitive(GTK_WIDGET(s->convert_btn), !u->busy && (s->selected_file != NULL || multi));
        gtk_widget_set_sensitive(GTK_WIDGET(s->installed_list), !u->busy);
        gtk_widget_set_visible(GTK_WIDGET(s->progress), u->busy);
        if (u->busy) {
            if (u->fraction < 0) {
                if (!s->pulse_timer_id) {
                    s->pulse_timer_id = g_timeout_add(80, on_pulse_tick, s);
                }
            } else {
                ui_stop_pulse(s);
                gtk_progress_bar_set_fraction(s->progress, u->fraction);
            }
        } else {
            ui_stop_pulse(s);
        }
        const char *txt = u->text ? u->text : "";
        const char *cls = "dim-label";
        if (!u->busy && g_str_has_prefix(txt, "Gagal")) cls = "error";
        else if (!u->busy && u->fraction >= 1.0) cls = "success";
        ui_set_status_style(s->status_label, cls);
        gtk_label_set_text(s->status_label, txt);
        if (!u->busy) {
            ui_convert_set_log(s, u->log_text);
            if (u->fraction >= 1.0) {
                ui_installed_refresh(s);
            }
        }
    }
    if (!u->busy) {
        app_state_unref(s);
    }
    return G_SOURCE_REMOVE;
}

void ui_post_status(gpointer user_data, gboolean busy, const char *text, double fraction, const char *log_text) {
    UiUpdate *u = g_new0(UiUpdate, 1);
    u->state = app_state_ref(user_data);
    u->busy = busy;
    u->text = g_strdup(text);
    u->fraction = fraction;
    u->log_text = g_strdup(log_text);
    g_idle_add_full(G_PRIORITY_DEFAULT_IDLE, apply_ui_update, u, ui_update_free);
}
