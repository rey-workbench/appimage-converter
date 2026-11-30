# appimage2deb

GTK4/libadwaita GUI & CLI converter for `.AppImage` → `.deb`.

## Build & Install

```bash
sudo apt install build-essential pkg-config libadwaita-1-dev libgtk-4-dev dpkg-dev
make
make install-user   # or: make install (system-wide)
```

## CLI Usage

```bash
appimage2deb --version
appimage2deb --cli [--no-install] [--pkg NAME] [--ver VER] [--desc TEXT] [--categories CATS] [--out DIR] <file.AppImage...>
```

## Features

- GUI (GTK4/libadwaita) & CLI with single or batch `.AppImage` conversion
- Auto-detects `.desktop` metadata, icon, ELF architecture, and `Installed-Size`
- Extraction fallback via `unsquashfs` when FUSE / `--appimage-extract` is unavailable
- Installed packages tab with size display, direct launch, and purge confirmation dialog

## Versioning & Auto Release

Version is derived from git tags (`APP_VERSION` via `git describe --tags --always`).
Every push to `main` triggers [release.yml](.github/workflows/release.yml) to auto-bump
the patch `v*` tag, build `.deb` + `.tar.gz` + `SHA256SUMS.txt`, and publish a GitHub Release.
Pushing an explicit `v*` tag (e.g. `v1.1.0`) uses that tag directly.
