#ifndef PKG_UTILS_H
#define PKG_UTILS_H

#include <glib.h>

char *sanitize_pkg(const char *input);
char *suggest_pkg_from_filename(const char *filename);
char *sanitize_ver(const char *input);
char *extract_ver_from_filename(const char *filename);
gboolean is_appimage_path(const char *path);

#endif
