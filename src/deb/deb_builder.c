#include "deb_builder.h"
#include <string.h>

typedef struct {
    char *appimage;
    char *pkg;
    char *ver;
    char *desc;
    char *categories;
    char *outdir;
    gboolean auto_install;
    DebStatusCb status_cb;
    gpointer user_data;
} WorkerArgs;

static const char *BUILD_SCRIPT =
    "set -euo pipefail\n"
    "HOST_ARCH=$(dpkg --print-architecture)\n"
    "ELF_MACH=$(od -An -t u2 -j 18 -N 2 \"$APPIMAGE\" 2>/dev/null | tr -d ' ' || true)\n"
    "case \"$ELF_MACH\" in\n"
    "  62)  APP_ARCH=amd64 ;;\n"
    "  183) APP_ARCH=arm64 ;;\n"
    "  3)   APP_ARCH=i386 ;;\n"
    "  40)  APP_ARCH=armhf ;;\n"
    "  *)   APP_ARCH=\"$HOST_ARCH\" ;;\n"
    "esac\n"
    "if [ \"$AUTO_INSTALL\" = '1' ] && [ \"$APP_ARCH\" != \"$HOST_ARCH\" ]; then\n"
    "  echo \"Arsitektur AppImage ($APP_ARCH) tidak cocok dengan sistem ($HOST_ARCH)\" >&2\n"
    "  exit 1\n"
    "fi\n"
    "ARCH=\"$APP_ARCH\"\n"
    "APP_KB=$(du -k \"$APPIMAGE\" | cut -f1)\n"
    "SHM_FREE=$(df -k /dev/shm 2>/dev/null | awk 'NR==2{print $4}' || echo 0)\n"
    "if [ -w /dev/shm ] && [ \"${SHM_FREE:-0}\" -gt $((APP_KB * 5 + 262144)) ]; then\n"
    "  WORKDIR=$(mktemp -d -p /dev/shm)\n"
    "else\n"
    "  WORKDIR=$(mktemp -d)\n"
    "fi\n"
    "trap 'rm -rf \"$WORKDIR\"' EXIT\n"
    "DEBROOT=\"${WORKDIR}/${PKG}_${VER}_${ARCH}\"\n"
    "DEST_DIR=\"${OUTDIR:-$(dirname \"$APPIMAGE\")}\"\n"
    "mkdir -p \"$DEST_DIR\"\n"
    "OUTFILE=\"${DEST_DIR}/${PKG}_${VER}_${ARCH}.deb\"\n"
    "APP_BIN=\"$APPIMAGE\"\n"
    "if [ ! -x \"$APP_BIN\" ]; then\n"
    "  cp \"$APPIMAGE\" \"${WORKDIR}/app.AppImage\"\n"
    "  chmod +x \"${WORKDIR}/app.AppImage\"\n"
    "  APP_BIN=\"${WORKDIR}/app.AppImage\"\n"
    "fi\n"
    "EXTRACTED=0\n"
    "if [ \"$APP_ARCH\" = \"$HOST_ARCH\" ]; then\n"
    "  if (cd \"$WORKDIR\" && \"$APP_BIN\" --appimage-extract >/dev/null 2>&1) && [ -d \"${WORKDIR}/squashfs-root\" ]; then\n"
    "    EXTRACTED=1\n"
    "  fi\n"
    "fi\n"
    "if [ \"$EXTRACTED\" = '0' ] && command -v unsquashfs >/dev/null 2>&1; then\n"
    "  OFFSET=\"\"\n"
    "  if command -v readelf >/dev/null 2>&1; then\n"
    "    OFFSET=$(readelf -h \"$APP_BIN\" 2>/dev/null | awk '/Start of section headers:/{shoff=$5} /Size of section headers:/{shent=$5} /Number of section headers:/{shnum=$5} END{if(shoff && shent && shnum) print shoff + shent * shnum}')\n"
    "  fi\n"
    "  if [ -z \"$OFFSET\" ] || [ \"$OFFSET\" -le 0 ] 2>/dev/null; then\n"
    "    OFFSET=$(grep -aob -m1 'hsqs' \"$APP_BIN\" | cut -d: -f1 || true)\n"
    "  fi\n"
    "  if [ -n \"$OFFSET\" ]; then\n"
    "    rm -rf \"${WORKDIR}/squashfs-root\"\n"
    "    unsquashfs -q -o \"$OFFSET\" -d \"${WORKDIR}/squashfs-root\" \"$APP_BIN\" >/dev/null\n"
    "    EXTRACTED=1\n"
    "  fi\n"
    "fi\n"
    "if [ ! -e \"${WORKDIR}/squashfs-root/AppRun\" ]; then\n"
    "  echo 'AppRun tidak ditemukan di dalam AppImage' >&2\n"
    "  exit 1\n"
    "fi\n"
    "mkdir -p \"${DEBROOT}/DEBIAN\" \"${DEBROOT}/opt\" \"${DEBROOT}/usr/bin\" \\\n"
    "         \"${DEBROOT}/usr/share/applications\" \"${DEBROOT}/usr/share/pixmaps\" \\\n"
    "         \"${DEBROOT}/usr/share/icons/hicolor\"\n"
    "mv \"${WORKDIR}/squashfs-root\" \"${DEBROOT}/opt/${PKG}\"\n"
    "ln -s \"/opt/${PKG}/AppRun\" \"${DEBROOT}/usr/bin/${PKG}\"\n"
    "if [ -d \"${DEBROOT}/opt/${PKG}/usr/share/icons/hicolor\" ]; then\n"
    "  cp -a \"${DEBROOT}/opt/${PKG}/usr/share/icons/hicolor/.\" \"${DEBROOT}/usr/share/icons/hicolor/\"\n"
    "fi\n"
    "find \"${DEBROOT}/opt/${PKG}\" -maxdepth 1 \\( -name '*.png' -o -name '*.svg' \\) -exec cp -L {} \"${DEBROOT}/usr/share/pixmaps/\" \\;\n"
    "DESKTOP_SRC=$(find \"${DEBROOT}/opt/${PKG}\" -maxdepth 1 -name '*.desktop' | head -n 1 || true)\n"
    "if [ -n \"$DESKTOP_SRC\" ]; then\n"
    "  DESKTOP_BASE=$(basename \"$DESKTOP_SRC\")\n"
    "  case \"$DESKTOP_BASE\" in\n"
    "    default.desktop|app.desktop|AppRun.desktop) DESKTOP_BASE=\"${PKG}.desktop\" ;;\n"
    "  esac\n"
    "  ICON_RAW=$(grep -m1 '^Icon=' \"$DESKTOP_SRC\" | cut -d= -f2- || true)\n"
    "  ICON_CLEAN=$(basename \"${ICON_RAW:-$PKG}\")\n"
    "  ICON_CLEAN=\"${ICON_CLEAN%.*}\"\n"
    "  [ -z \"$ICON_CLEAN\" ] && ICON_CLEAN=\"$PKG\"\n"
    "  awk -v cmd=\"/usr/bin/${PKG} %U\" -v cat=\"$CATEGORIES\" -v ico=\"$ICON_CLEAN\" \\\n"
    "    '!done && /^Exec=/{print \"Exec=\" cmd; done=1; next} \\\n"
    "     /^TryExec=/{next} \\\n"
    "     /^Icon=/{print \"Icon=\" ico; has_ico=1; next} \\\n"
    "     cat != \"\" && /^Categories=/{print \"Categories=\" cat; has_cat=1; next} \\\n"
    "     {print} \\\n"
    "     END{if (!has_ico) print \"Icon=\" ico; if (cat != \"\" && !has_cat) print \"Categories=\" cat}' \\\n"
    "    \"$DESKTOP_SRC\" > \"${DEBROOT}/usr/share/applications/${DESKTOP_BASE}\"\n"
    "else\n"
    "  ICON_CLEAN=\"$PKG\"\n"
    "  CAT_VAL=\"${CATEGORIES:-Utility;}\"\n"
    "  printf '[Desktop Entry]\\nName=%s\\nExec=/usr/bin/%s %%U\\nIcon=%s\\nType=Application\\nCategories=%s\\n' \\\n"
    "    \"$PKG\" \"$PKG\" \"$ICON_CLEAN\" \"$CAT_VAL\" > \"${DEBROOT}/usr/share/applications/${PKG}.desktop\"\n"
    "fi\n"
    "if [ -z \"$(find \"${DEBROOT}/usr/share/pixmaps\" \"${DEBROOT}/usr/share/icons/hicolor\" -type f \\( -name \"${ICON_CLEAN}.png\" -o -name \"${ICON_CLEAN}.svg\" -o -name \"${ICON_CLEAN}.xpm\" \\) 2>/dev/null | head -n 1)\" ]; then\n"
    "  if [ -e \"${DEBROOT}/opt/${PKG}/.DirIcon\" ]; then\n"
    "    cp -L \"${DEBROOT}/opt/${PKG}/.DirIcon\" \"${DEBROOT}/usr/share/pixmaps/${ICON_CLEAN}.png\" 2>/dev/null || true\n"
    "  fi\n"
    "fi\n"
    "chmod 644 \"${DEBROOT}/usr/share/applications/\"*.desktop 2>/dev/null || true\n"
    "chmod 644 \"${DEBROOT}/usr/share/pixmaps/\"* 2>/dev/null || true\n"
    "INSTALLED_KB=$(du -sk \"$DEBROOT\" | cut -f1)\n"
    "DESC_VAL=\"${DESC:-$PKG converted from AppImage}\"\n"
    "printf 'Package: %s\\nVersion: %s\\nSection: utils\\nPriority: optional\\nArchitecture: %s\\nInstalled-Size: %s\\nMaintainer: app2deb <local@app2deb>\\nDescription: %s\\n' \\\n"
    "  \"$PKG\" \"$VER\" \"$ARCH\" \"$INSTALLED_KB\" \"$DESC_VAL\" > \"${DEBROOT}/DEBIAN/control\"\n"
    "cat <<POST > \"${DEBROOT}/DEBIAN/postinst\"\n"
    "#!/bin/sh\nset -e\n"
    "if [ -f \"/opt/${PKG}/chrome-sandbox\" ]; then chown root:root \"/opt/${PKG}/chrome-sandbox\"; chmod 4755 \"/opt/${PKG}/chrome-sandbox\"; fi\n"
    "update-desktop-database /usr/share/applications >/dev/null 2>&1 || true\n"
    "update-mime-database /usr/share/mime >/dev/null 2>&1 || true\n"
    "gtk-update-icon-cache -f -t /usr/share/icons/hicolor >/dev/null 2>&1 || true\n"
    "POST\n"
    "cat <<POSTRM > \"${DEBROOT}/DEBIAN/postrm\"\n"
    "#!/bin/sh\nset -e\n"
    "update-desktop-database /usr/share/applications >/dev/null 2>&1 || true\n"
    "update-mime-database /usr/share/mime >/dev/null 2>&1 || true\n"
    "gtk-update-icon-cache -f -t /usr/share/icons/hicolor >/dev/null 2>&1 || true\n"
    "POSTRM\n"
    "chmod 755 \"${DEBROOT}/DEBIAN/postinst\" \"${DEBROOT}/DEBIAN/postrm\"\n"
    "dpkg-deb --root-owner-group --threads-max=\"$(nproc)\" -Zzstd -z1 --build \"$DEBROOT\" \"$OUTFILE\"\n"
    "if [ \"$AUTO_INSTALL\" = '1' ]; then pkexec dpkg -i \"$OUTFILE\"; fi\n"
    "echo \"OUTFILE:$OUTFILE\"\n";

static char *sanitize_single_line(const char *s) {
    if (!s) return g_strdup("");
    GString *out = g_string_new("");
    for (const char *p = s; *p; p++) {
        g_string_append_c(out, (*p == '\n' || *p == '\r') ? ' ' : *p);
    }
    return g_string_free(out, FALSE);
}

int deb_builder_run_sync(const DebBuildOpts *opts, char **out_msg, char **out_log) {
    char **envp = g_get_environ();
    char *desc = sanitize_single_line(opts->desc);
    char *cats = sanitize_single_line(opts->categories);

    envp = g_environ_setenv(envp, "APPIMAGE", opts->appimage, TRUE);
    envp = g_environ_setenv(envp, "PKG", opts->pkg, TRUE);
    envp = g_environ_setenv(envp, "VER", opts->ver, TRUE);
    envp = g_environ_setenv(envp, "DESC", desc, TRUE);
    envp = g_environ_setenv(envp, "CATEGORIES", cats, TRUE);
    envp = g_environ_setenv(envp, "OUTDIR", opts->outdir ? opts->outdir : "", TRUE);
    envp = g_environ_setenv(envp, "AUTO_INSTALL", opts->auto_install ? "1" : "0", TRUE);

    char *argv[] = {"/bin/bash", "-c", (char *)BUILD_SCRIPT, NULL};
    char *out = NULL, *err = NULL;
    int exit_status = 0;
    GError *gerr = NULL;

    gboolean ok = g_spawn_sync(NULL, argv, envp, 0, NULL, NULL, &out, &err, &exit_status, &gerr);
    GString *log = g_string_new("");
    if (out && *out) g_string_append(log, out);
    if (err && *err) {
        if (log->len > 0) g_string_append_c(log, '\n');
        g_string_append(log, err);
    }

    int rc = 0;
    if (!ok || exit_status != 0) {
        rc = 1;
        const char *reason = gerr ? gerr->message : (err && *err ? err : "Exit error");
        if (out_msg) *out_msg = g_strdup_printf("Gagal: %s", reason);
    } else {
        const char *marker = out ? strstr(out, "OUTFILE:") : NULL;
        char *path = marker ? g_strstrip(g_strdup(marker + 8)) : g_strdup("");
        if (out_msg) {
            *out_msg = g_strdup_printf("Selesai! %s\n%s",
                opts->auto_install ? "Paket sudah ter-install via dpkg." : "File .deb berhasil dibuat:",
                path);
        }
        g_free(path);
    }

    if (out_log) *out_log = g_string_free(log, FALSE);
    else g_string_free(log, TRUE);

    g_clear_error(&gerr);
    g_free(out);
    g_free(err);
    g_free(desc);
    g_free(cats);
    g_strfreev(envp);
    return rc;
}

static gpointer worker_thread(gpointer data) {
    WorkerArgs *a = data;
    a->status_cb(a->user_data, TRUE, "Mengekstrak & membangun paket .deb...", -1.0, NULL);

    DebBuildOpts opts = {
        .appimage = a->appimage,
        .pkg = a->pkg,
        .ver = a->ver,
        .desc = a->desc,
        .categories = a->categories,
        .outdir = a->outdir,
        .auto_install = a->auto_install,
    };
    char *msg = NULL, *log = NULL;
    int rc = deb_builder_run_sync(&opts, &msg, &log);
    a->status_cb(a->user_data, FALSE, msg, rc == 0 ? 1.0 : 0.0, log);

    g_free(msg);
    g_free(log);
    g_free(a->appimage);
    g_free(a->pkg);
    g_free(a->ver);
    g_free(a->desc);
    g_free(a->categories);
    g_free(a->outdir);
    g_free(a);
    return NULL;
}

void deb_builder_start(const DebBuildOpts *opts, DebStatusCb status_cb, gpointer user_data) {
    WorkerArgs *a = g_new0(WorkerArgs, 1);
    a->appimage = g_strdup(opts->appimage);
    a->pkg = g_strdup(opts->pkg);
    a->ver = g_strdup(opts->ver);
    a->desc = g_strdup(opts->desc);
    a->categories = g_strdup(opts->categories);
    a->outdir = g_strdup(opts->outdir);
    a->auto_install = opts->auto_install;
    a->status_cb = status_cb;
    a->user_data = user_data;
    g_thread_unref(g_thread_new("app2deb-worker", worker_thread, a));
}
