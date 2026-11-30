#ifndef DEB_PKG_MGR_H
#define DEB_PKG_MGR_H

#include "deb_types.h"

typedef struct {
    char *pkg;
    char *ver;
    guint64 size_kb;
} InstalledPkg;

GPtrArray *deb_list_installed(void);
char *deb_installed_version(const char *pkg);
void installed_pkg_free(InstalledPkg *p);
void deb_uninstall_start(const char *pkg, DebStatusCb cb, gpointer user_data);
int deb_uninstall_sync(const char *pkg, char **out_msg, char **out_log);

#endif
