PKG_CONFIG?=pkg-config

PKGS="wlroots-0.20" wayland-server xkbcommon
CFLAGS_PKG_CONFIG!=$(PKG_CONFIG) --cflags $(PKGS)
CFLAGS+=$(CFLAGS_PKG_CONFIG)
LIBS!=$(PKG_CONFIG) --libs $(PKGS)

WAYLAND_SCANNER?=$(shell $(PKG_CONFIG) --variable=wayland_scanner wayland-scanner)

all: pokidee

# Vendored protocol; wlroots's layer-shell header requires the generated one.
wlr-layer-shell-unstable-v1-protocol.h: protocol/wlr-layer-shell-unstable-v1.xml
	$(WAYLAND_SCANNER) server-header $< $@

src/pokidee.o: src/pokidee.c wlr-layer-shell-unstable-v1-protocol.h
	$(CC) -c $< -g -Werror $(CFLAGS) -I. -DWLR_USE_UNSTABLE -o $@
pokidee: src/pokidee.o
	$(CC) $^ -g -Werror $(CFLAGS) $(LDFLAGS) $(LIBS) -o $@

clean:
	rm -f pokidee src/pokidee.o wlr-layer-shell-unstable-v1-protocol.h

.PHONY: all clean
