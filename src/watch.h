#ifndef WATCH_H
#define WATCH_H

#include <glib.h>

int watch_run(int argc, char **argv);
GPtrArray *watch_dirs_load(void);
void watch_dirs_save(GPtrArray *dirs);

#endif
