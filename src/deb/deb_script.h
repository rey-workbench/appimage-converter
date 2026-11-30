#ifndef DEB_SCRIPT_H
#define DEB_SCRIPT_H

#define SH_PREPARE_APP_BIN \
    "APP_BIN=\"$APPIMAGE\"\n" \
    "if [ ! -x \"$APP_BIN\" ]; then\n" \
    "  cp \"$APPIMAGE\" \"${WORKDIR}/app.AppImage\"\n" \
    "  chmod +x \"${WORKDIR}/app.AppImage\"\n" \
    "  APP_BIN=\"${WORKDIR}/app.AppImage\"\n" \
    "fi\n"

#define SH_FIND_SQUASHFS_OFFSET \
    "OFFSET=\"\"\n" \
    "if command -v readelf >/dev/null 2>&1; then\n" \
    "  OFFSET=$(readelf -h \"$APP_BIN\" 2>/dev/null | awk " \
    "'/Start of section headers:/{shoff=$5} /Size of section headers:/{shent=$5} " \
    "/Number of section headers:/{shnum=$5} END{if(shoff && shent && shnum) print shoff + shent * shnum}')\n" \
    "fi\n" \
    "if [ -z \"$OFFSET\" ] || [ \"$OFFSET\" -le 0 ] 2>/dev/null; then\n" \
    "  OFFSET=$(grep -aob -m1 'hsqs' \"$APP_BIN\" | cut -d: -f1 || true)\n" \
    "fi\n"

extern const char *DEB_BUILD_SCRIPT;

#endif
