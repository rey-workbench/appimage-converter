CC      = gcc
APP_VERSION ?= $(shell git describe --tags --always --dirty 2>/dev/null || echo dev)
CFLAGS  = -O2 -Wall -Wextra -DAPP_VERSION=\"$(APP_VERSION)\" -Isrc -Isrc/ui -Isrc/deb $(shell pkg-config --cflags libadwaita-1)
LIBS    = $(shell pkg-config --libs libadwaita-1)
TARGET  = appimage2deb
SRCS    = $(wildcard src/*.c src/ui/*.c src/deb/*.c)
OBJS    = $(patsubst src/%.c,build/%.o,$(SRCS))

all: $(TARGET)

$(TARGET): $(OBJS)
	$(CC) $(OBJS) -o $(TARGET) $(LIBS)

build/%.o: src/%.c
	@mkdir -p $(dir $@)
	$(CC) $(CFLAGS) -c $< -o $@

run: $(TARGET)
	./$(TARGET)

install: $(TARGET)
	sudo install -m 755 $(TARGET) /usr/local/bin/$(TARGET)
	sudo install -Dm 644 data/local.appimage2deb.gui.desktop /usr/local/share/applications/local.appimage2deb.gui.desktop
	sudo install -Dm 644 data/appimage2deb.svg /usr/local/share/icons/hicolor/scalable/apps/appimage2deb.svg
	sudo gtk-update-icon-cache -f -t /usr/local/share/icons/hicolor >/dev/null 2>&1 || true

install-user: $(TARGET)
	install -Dm 644 data/appimage2deb.svg ~/.local/share/icons/hicolor/scalable/apps/appimage2deb.svg
	sed 's|^Exec=.*|Exec=$(CURDIR)/$(TARGET) %f|' data/local.appimage2deb.gui.desktop | install -Dm 644 /dev/stdin ~/.local/share/applications/local.appimage2deb.gui.desktop
	gtk-update-icon-cache -f -t ~/.local/share/icons/hicolor >/dev/null 2>&1 || true
	update-desktop-database ~/.local/share/applications >/dev/null 2>&1 || true

deb: $(TARGET)
	@ARCH=$$(dpkg --print-architecture); \
	VER=$$(echo "$(APP_VERSION)" | sed 's/^v//'); \
	echo "$$VER" | grep -qE '^[0-9]' || VER="0.0.0-$$VER"; \
	STAGE="build/pkg_$${VER}_$${ARCH}"; \
	rm -rf "$$STAGE"; \
	install -Dm 755 $(TARGET) "$$STAGE/usr/bin/$(TARGET)"; \
	sed 's|^Exec=.*|Exec=/usr/bin/$(TARGET) %f|' data/local.appimage2deb.gui.desktop | install -Dm 644 /dev/stdin "$$STAGE/usr/share/applications/local.appimage2deb.gui.desktop"; \
	install -Dm 644 data/appimage2deb.svg "$$STAGE/usr/share/icons/hicolor/scalable/apps/appimage2deb.svg"; \
	mkdir -p "$$STAGE/DEBIAN"; \
	printf "Package: appimage2deb\nVersion: %s\nSection: utils\nPriority: optional\nArchitecture: %s\nDepends: libadwaita-1-0, libgtk-4-1\nMaintainer: rey-workbench <noreply@github.com>\nDescription: Convert AppImage packages to Debian .deb\n" "$$VER" "$$ARCH" > "$$STAGE/DEBIAN/control"; \
	dpkg-deb --root-owner-group -Zzstd -z1 --build "$$STAGE" "appimage2deb_$${VER}_$${ARCH}.deb"

install-watch:
	mkdir -p ~/.config/systemd/user
	printf '[Unit]\nDescription=appimage2deb AppImage Watcher\n\n[Service]\nExecStart=/usr/bin/$(TARGET) --watch\nRestart=on-failure\n\n[Install]\nWantedBy=default.target\n' > ~/.config/systemd/user/appimage2deb-watch.service
	systemctl --user daemon-reload
	systemctl --user enable --now appimage2deb-watch.service

uninstall-watch:
	systemctl --user disable --now appimage2deb-watch.service >/dev/null 2>&1 || true
	rm -f ~/.config/systemd/user/appimage2deb-watch.service
	systemctl --user daemon-reload

asan:
	$(MAKE) clean
	$(MAKE) CFLAGS="-O1 -g -Wall -Wextra -fsanitize=address,undefined -DAPP_VERSION=\\\"$(APP_VERSION)\\\" -Isrc -Isrc/ui -Isrc/deb $(shell pkg-config --cflags libadwaita-1)" LIBS="-fsanitize=address,undefined $(shell pkg-config --libs libadwaita-1)"

clean:
	rm -rf build $(TARGET)

compdb:
	@python3 -c 'import json,os,shlex,glob; cflags=shlex.split("$(CFLAGS)"); cwd=os.getcwd(); cmds=[{"directory":cwd,"arguments":["gcc"]+cflags+["-c",s],"file":s} for s in sorted(glob.glob("src/**/*.c",recursive=True))]; json.dump(cmds,open("compile_commands.json","w"),indent=2)'

.PHONY: all run install install-user install-watch uninstall-watch deb asan clean compdb
