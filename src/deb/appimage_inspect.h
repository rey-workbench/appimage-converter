#ifndef APPIMAGE_INSPECT_H
#define APPIMAGE_INSPECT_H

#include <glib.h>

typedef struct {
    char *name;
    char *version;
    char *comment;
    char *categories;
    GBytes *icon_bytes;
} AppImageMeta;

typedef void (*DebInspectCb)(gpointer user_data, AppImageMeta *meta);

void deb_builder_inspect(const char *appimage, DebInspectCb cb, gpointer user_data);
void appimage_meta_free(AppImageMeta *meta);

#endif
