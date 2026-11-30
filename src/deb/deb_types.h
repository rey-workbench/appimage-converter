#ifndef DEB_TYPES_H
#define DEB_TYPES_H

#include <glib.h>

typedef void (*DebStatusCb)(gpointer user_data, gboolean busy, const char *text, double fraction, const char *log_text);

#endif
