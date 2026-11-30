# appimage2deb

GTK4/libadwaita GUI & CLI converter for `.AppImage` → `.deb`.

## Install via APT (Ubuntu/Debian)

```bash
curl -fsSL https://rey-workbench.github.io/appimage2deb/pubkey.gpg \
  | sudo gpg --yes --dearmor -o /usr/share/keyrings/appimage2deb.gpg

echo "deb [signed-by=/usr/share/keyrings/appimage2deb.gpg] https://rey-workbench.github.io/appimage2deb ./" \
  | sudo tee /etc/apt/sources.list.d/appimage2deb.list

sudo apt update && sudo apt install -y appimage2deb
```

## Build & Install from Source

```bash
sudo apt install build-essential pkg-config libadwaita-1-dev libgtk-4-dev dpkg-dev
make
make install-user   # or: make install (system-wide)
```

## CLI Usage

```bash
appimage2deb --version
appimage2deb --cli [--no-install] [--pkg NAME] [--ver VER] [--desc TEXT] [--categories CATS] [--out DIR] <file.AppImage...>
appimage2deb --watch [DIR...]
appimage2deb --uninstall <PKG>
appimage2deb --check-update
```

## Auto-Capture Watcher

`appimage2deb --watch` monitors folders for newly downloaded `.AppImage` files, sends a desktop notification (`GNotification`), and opens the GUI automatically.
If no directories are passed, it reads `~/.config/appimage2deb/watch.dirs` (editable from the **Auto-Watch Folders** button in the GUI) or defaults to `~/Downloads` and `~/Desktop`.
Run `make install-watch` (or toggle **Background Auto-Watch** in the GUI) to enable the systemd user service.

## Features

- GUI (GTK4/libadwaita) & CLI with single or batch `.AppImage` conversion
- Auto-detects `.desktop` metadata, icon, ELF architecture, and `Installed-Size`
- Extraction fallback via `unsquashfs` when FUSE / `--appimage-extract` is unavailable
- Installed packages tab with size display, direct launch, update from AppImage, and purge confirmation dialog
- Built-in Check for Updates button (queries GitHub Releases and upgrades via APT)
- Default `.AppImage` MIME handler banner with 1-click **Set as Default**

## Versioning & Auto Release

Version is derived from git tags (`APP_VERSION` via `git describe --tags --always`).
Every push to `main` triggers [release.yml](.github/workflows/release.yml) to auto-bump
the patch `v*` tag, build `.deb` + `.tar.gz` + `SHA256SUMS.txt`, and publish a GitHub Release.
Pushing an explicit `v*` tag (e.g. `v1.1.0`) uses that tag directly.
