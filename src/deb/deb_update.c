#include "deb_update.h"
#include <stdio.h>
#include <string.h>

static void parse_ver(const char *s, int *a, int *b, int *c) {
    *a = *b = *c = 0;
    if (s && (*s == 'v' || *s == 'V')) s++;
    if (s) sscanf(s, "%d.%d.%d", a, b, c);
}

gboolean deb_is_newer_ver(const char *cur, const char *lat) {
    int c1, c2, c3, l1, l2, l3;
    parse_ver(cur, &c1, &c2, &c3); parse_ver(lat, &l1, &l2, &l3);
    return l1 != c1 ? l1 > c1 : (l2 != c2 ? l2 > c2 : l3 > c3);
}

char *deb_fetch_latest_version(char **out_err) {
    char *argv[] = {"curl", "-fsSL", "--max-time", "8",
        "https://api.github.com/repos/rey-workbench/appimage2deb/releases/latest", NULL};
    char *out = NULL, *err = NULL;
    int st = 0;
    GError *gerr = NULL;
    gboolean ok = g_spawn_sync(NULL, argv, NULL, G_SPAWN_SEARCH_PATH, NULL, NULL, &out, &err, &st, &gerr);
    const char *p = (ok && st == 0 && out) ? strstr(out, "\"tag_name\"") : NULL;
    const char *q1 = p ? strchr(p + 10, '"') : NULL;
    const char *q2 = q1 ? strchr(q1 + 1, '"') : NULL;
    char *latest = (q1 && q2 && q2 > q1 + 1) ? g_strndup(q1 + 1, q2 - q1 - 1) : NULL;
    if (!latest && out_err)
        *out_err = g_strdup(gerr ? gerr->message : (err && *err ? err : "Could not fetch release info."));
    g_free(out); g_free(err); g_clear_error(&gerr);
    return latest;
}
