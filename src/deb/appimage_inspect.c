#include "appimage_inspect.h"
#include <string.h>
#include <unistd.h>

typedef struct {
    char *appimage;
    DebInspectCb cb;
    gpointer user_data;
} InspectArgs;

static const char *INSPECT_SCRIPT =
    "set -e\n"
    "WORKDIR=$(mktemp -d)\n"
    "trap 'rm -rf \"$WORKDIR\"' EXIT\n"
    "APP_BIN=\"$APPIMAGE\"\n"
    "if [ ! -x \"$APP_BIN\" ]; then\n"
    "  cp \"$APPIMAGE\" \"${WORKDIR}/app.AppImage\"\n"
    "  chmod +x \"${WORKDIR}/app.AppImage\"\n"
    "  APP_BIN=\"${WORKDIR}/app.AppImage\"\n"
    "fi\n"
    "cd \"$WORKDIR\"\n"
    "if ! \"$APP_BIN\" --appimage-extract '*.desktop' >/dev/null 2>&1 || [ ! -d squashfs-root ]; then\n"
    "  if command -v unsquashfs >/dev/null 2>&1; then\n"
    "    OFFSET=\"\"\n"
    "    if command -v readelf >/dev/null 2>&1; then\n"
    "      OFFSET=$(readelf -h \"$APP_BIN\" 2>/dev/null | awk '/Start of section headers:/{shoff=$5} /Size of section headers:/{shent=$5} /Number of section headers:/{shnum=$5} END{if(shoff && shent && shnum) print shoff + shent * shnum}')\n"
    "    fi\n"
    "    if [ -z \"$OFFSET\" ] || [ \"$OFFSET\" -le 0 ] 2>/dev/null; then\n"
    "      OFFSET=$(grep -aob -m1 'hsqs' \"$APP_BIN\" | cut -d: -f1 || true)\n"
    "    fi\n"
    "    if [ -n \"$OFFSET\" ]; then\n"
    "      unsquashfs -q -o \"$OFFSET\" -d squashfs-root \"$APP_BIN\" '*.desktop' '.DirIcon' '*.png' '*.svg' >/dev/null 2>&1 || true\n"
    "    fi\n"
    "  fi\n"
    "fi\n"
    "\"$APP_BIN\" --appimage-extract '.DirIcon' >/dev/null 2>&1 || true\n"
    "if [ -L squashfs-root/.DirIcon ]; then\n"
    "  TARGET=$(readlink squashfs-root/.DirIcon)\n"
    "  TARGET=\"${TARGET#./}\"\n"
    "  \"$APP_BIN\" --appimage-extract \"$TARGET\" >/dev/null 2>&1 || true\n"
    "fi\n"
    "if [ ! -e squashfs-root/.DirIcon ]; then\n"
    "  \"$APP_BIN\" --appimage-extract '*.png' >/dev/null 2>&1 || true\n"
    "  \"$APP_BIN\" --appimage-extract '*.svg' >/dev/null 2>&1 || true\n"
    "fi\n"
    "DESKTOP=$(find squashfs-root -maxdepth 1 -name '*.desktop' 2>/dev/null | head -n 1 || true)\n"
    "if [ -n \"$DESKTOP\" ]; then\n"
    "  echo \"DESKTOP_START\"\n"
    "  cat \"$DESKTOP\"\n"
    "  echo \"DESKTOP_END\"\n"
    "fi\n"
    "if [ -e squashfs-root/.DirIcon ]; then\n"
    "  cp -L squashfs-root/.DirIcon \"$ICON_OUT\" 2>/dev/null || true\n"
    "else\n"
    "  FALLBACK_ICON=$(find squashfs-root -maxdepth 1 \\( -name '*.png' -o -name '*.svg' \\) 2>/dev/null | head -n 1 || true)\n"
    "  if [ -n \"$FALLBACK_ICON\" ]; then cp -L \"$FALLBACK_ICON\" \"$ICON_OUT\" 2>/dev/null || true; fi\n"
    "fi\n";

void appimage_meta_free(AppImageMeta *meta) {
    if (!meta) return;
    g_free(meta->name);
    g_free(meta->version);
    g_free(meta->comment);
    g_free(meta->categories);
    if (meta->icon_bytes) g_bytes_unref(meta->icon_bytes);
    g_free(meta);
}

static gpointer inspect_thread(gpointer data) {
    InspectArgs *a = data;
    char *icon_tmp = g_build_filename(g_get_tmp_dir(), "app2deb-icon-XXXXXX", NULL);
    int fd = g_mkstemp(icon_tmp);
    if (fd >= 0) close(fd);

    char **envp = g_get_environ();
    envp = g_environ_setenv(envp, "APPIMAGE", a->appimage, TRUE);
    envp = g_environ_setenv(envp, "ICON_OUT", icon_tmp, TRUE);

    char *argv[] = {"/bin/bash", "-c", (char *)INSPECT_SCRIPT, NULL};
    char *out = NULL;
    g_spawn_sync(NULL, argv, envp, G_SPAWN_STDERR_TO_DEV_NULL, NULL, NULL, &out, NULL, NULL, NULL);

    AppImageMeta *meta = g_new0(AppImageMeta, 1);
    if (out) {
        const char *s = strstr(out, "DESKTOP_START\n");
        const char *e = strstr(out, "DESKTOP_END");
        if (s && e && e > s) {
            s += strlen("DESKTOP_START\n");
            char *desktop_txt = g_strndup(s, e - s);
            GKeyFile *kf = g_key_file_new();
            if (g_key_file_load_from_data(kf, desktop_txt, -1, G_KEY_FILE_NONE, NULL)) {
                meta->name = g_key_file_get_string(kf, "Desktop Entry", "Name", NULL);
                meta->version = g_key_file_get_string(kf, "Desktop Entry", "X-AppImage-Version", NULL);
                meta->comment = g_key_file_get_string(kf, "Desktop Entry", "Comment", NULL);
                meta->categories = g_key_file_get_string(kf, "Desktop Entry", "Categories", NULL);
            }
            g_key_file_free(kf);
            g_free(desktop_txt);
        }
    }

    gchar *icon_data = NULL;
    gsize icon_len = 0;
    if (g_file_get_contents(icon_tmp, &icon_data, &icon_len, NULL) && icon_len > 0) {
        meta->icon_bytes = g_bytes_new_take(icon_data, icon_len);
    } else {
        g_free(icon_data);
    }
    unlink(icon_tmp);
    g_free(icon_tmp);
    g_free(out);
    g_strfreev(envp);

    a->cb(a->user_data, meta);
    g_free(a->appimage);
    g_free(a);
    return NULL;
}

void deb_builder_inspect(const char *appimage, DebInspectCb cb, gpointer user_data) {
    InspectArgs *a = g_new0(InspectArgs, 1);
    a->appimage = g_strdup(appimage);
    a->cb = cb;
    a->user_data = user_data;
    g_thread_unref(g_thread_new("app2deb-inspect", inspect_thread, a));
}
