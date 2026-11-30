#include "pkg_utils.h"
#include <string.h>

char *sanitize_pkg(const char *input) {
    GString *out = g_string_new("");
    char *lower = g_ascii_strdown(input ? input : "", -1);
    if (g_str_has_suffix(lower, ".appimage")) {
        lower[strlen(lower) - 9] = '\0';
    }
    gboolean prev_dash = TRUE;
    for (const char *p = lower; *p; p++) {
        if (g_ascii_isalnum(*p) || *p == '.' || *p == '+') {
            if (out->len == 0 && !g_ascii_isalnum(*p)) continue;
            g_string_append_c(out, *p);
            prev_dash = FALSE;
        } else if (!prev_dash) {
            g_string_append_c(out, '-');
            prev_dash = TRUE;
        }
    }
    while (out->len > 0 && out->str[out->len - 1] == '-') {
        g_string_truncate(out, out->len - 1);
    }
    g_free(lower);
    if (out->len < 2) {
        g_string_assign(out, "appimage-app");
    }
    return g_string_free(out, FALSE);
}

char *suggest_pkg_from_filename(const char *filename) {
    if (!filename) return sanitize_pkg("");
    char *work = g_strdup(filename);
    GRegex *re = g_regex_new(
        "(?:[-_]v?[0-9]+\\.[0-9]+.*|[-_](?:x86_64|amd64|aarch64|arm64|linux))?\\.appimage$",
        G_REGEX_CASELESS, 0, NULL);
    if (re) {
        char *stripped = g_regex_replace(re, work, -1, 0, "", 0, NULL);
        g_free(work);
        work = stripped;
        g_regex_unref(re);
    }
    char *res = sanitize_pkg(work);
    g_free(work);
    return res;
}

char *sanitize_ver(const char *input) {
    GString *out = g_string_new("");
    if (input) {
        for (const char *p = input; *p; p++) {
            if (g_ascii_isalnum(*p) || *p == '.' || *p == '+' || *p == '~' || *p == '-' || *p == ':') {
                if (out->len == 0 && !g_ascii_isdigit(*p)) continue;
                g_string_append_c(out, *p);
            }
        }
    }
    while (out->len > 0 && !g_ascii_isalnum(out->str[out->len - 1])) {
        g_string_truncate(out, out->len - 1);
    }
    if (out->len == 0) {
        g_string_assign(out, "1.0.0");
    }
    return g_string_free(out, FALSE);
}

char *extract_ver_from_filename(const char *filename) {
    if (!filename) return NULL;
    GRegex *re = g_regex_new("[-_]v?([0-9]+\\.[0-9]+(?:\\.[0-9]+)?(?:[-+~][0-9A-Za-z.]+)?)",
                             0, 0, NULL);
    GMatchInfo *mi = NULL;
    char *ver = NULL;
    if (re && g_regex_match(re, filename, 0, &mi)) {
        char *raw = g_match_info_fetch(mi, 1);
        ver = sanitize_ver(raw);
        g_free(raw);
    }
    if (mi) g_match_info_free(mi);
    if (re) g_regex_unref(re);
    return ver;
}

gboolean is_appimage_path(const char *path) {
    if (!path) return FALSE;
    char *lower = g_ascii_strdown(path, -1);
    gboolean valid = g_str_has_suffix(lower, ".appimage");
    g_free(lower);
    return valid;
}
