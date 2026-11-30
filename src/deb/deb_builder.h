#ifndef DEB_BUILDER_H
#define DEB_BUILDER_H

#include "deb_types.h"

typedef struct {
    const char *appimage;
    const char *pkg;
    const char *ver;
    const char *desc;
    const char *categories;
    const char *outdir;
    gboolean auto_install;
} DebBuildOpts;

void deb_builder_start(const DebBuildOpts *opts, DebStatusCb status_cb, gpointer user_data);
int deb_builder_run_sync(const DebBuildOpts *opts, char **out_msg, char **out_log);

#endif
