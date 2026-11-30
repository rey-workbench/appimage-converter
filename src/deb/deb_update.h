#ifndef DEB_UPDATE_H
#define DEB_UPDATE_H

#include <glib.h>

char *deb_fetch_latest_version(char **out_err);
gboolean deb_is_newer_ver(const char *cur, const char *lat);

#endif
