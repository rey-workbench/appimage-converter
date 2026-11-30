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
Pushing a `v*` tag (e.g. `v1.0.0`) triggers [release.yml](.github/workflows/release.yml)
to publish a GitHub Release with `.deb`, `.tar.gz`, and `SHA256SUMS.txt`.
