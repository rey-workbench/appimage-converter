#include "ui_convert.h"
#include "ui_common.h"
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

void ui_convert_update_hint(AppState *s, const char *pkg, const char *new_ver) {
    char *old_ver = deb_installed_version(pkg);
    if (!old_ver) return;
    char *msg = (g_strcmp0(old_ver, new_ver) == 0)
        ? g_strdup_printf("Already installed (v%s)", old_ver)
        : g_strdup_printf("Installed v%s → will update to v%s", old_ver, new_ver);
    ui_set_status_style(s->status_label, "dim-label");
    gtk_label_set_text(s->status_label, msg);
    g_free(msg);
    g_free(old_ver);
}

static void inspect_ui_update_free(gpointer data) {
    InspectUiUpdate *u = data;
    appimage_meta_free(u->meta);
    app_state_unref(u->state);
    g_free(u);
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
            ui_convert_update_hint(s, gtk_editable_get_text(GTK_EDITABLE(s->pkg_row)), v);
            g_free(v);
        }
        if (m->comment && *m->comment) gtk_editable_set_text(GTK_EDITABLE(s->desc_row), m->comment);
        if (m->categories && *m->categories) gtk_editable_set_text(GTK_EDITABLE(s->cat_row), m->categories);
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
    return G_SOURCE_REMOVE;
}

static void on_inspect_done(gpointer user_data, AppImageMeta *meta) {
    InspectCtx *ctx = user_data;
    InspectUiUpdate *u = g_new0(InspectUiUpdate, 1);
    u->state = ctx->state;
    u->meta = meta;
    u->gen = ctx->gen;
    g_free(ctx);
    g_idle_add_full(G_PRIORITY_DEFAULT_IDLE, apply_inspect_update, u, inspect_ui_update_free);
}

void ui_convert_inspect_start(AppState *s, const char *path) {
    InspectCtx *ctx = g_new0(InspectCtx, 1);
    ctx->state = app_state_ref(s);
    ctx->gen = ++s->inspect_gen;
    deb_builder_inspect(path, on_inspect_done, ctx);
}
