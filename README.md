# app2deb

GTK4/libadwaita GUI & CLI converter for `.AppImage` → `.deb`.

## Build & Install

```bash
sudo apt install build-essential pkg-config libadwaita-1-dev libgtk-4-dev dpkg-dev
make
make install-user   # or: make install (system-wide)
```

## CLI Usage

```bash
app2deb --version
app2deb --cli [--no-install] [--pkg NAME] [--ver VER] [--out DIR] <file.AppImage>
```

## Versioning & Auto Release

Version is derived from git tags (`APP_VERSION` via `git describe --tags --always`).
Every push to `main` triggers [release.yml](.github/workflows/release.yml) to auto-bump
the patch `v*` tag, build `.deb` + `.tar.gz` + `SHA256SUMS.txt`, and publish a GitHub Release.
Pushing an explicit `v*` tag (e.g. `v1.1.0`) uses that tag directly.
