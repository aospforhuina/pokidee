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

# 앱이 자기 창의 메뉴 주소를 알려주는 통로 (KDE appmenu). wlroots에는 없다.
#
# layer-shell과 달리 **마샬링 코드도 필요하다**: wlroots가 layer-shell의
# org_wlr_layer_shell_v1_interface 심볼을 자기 라이브러리에 갖고 있어서 헤더만
# 있으면 링크되지만, 이 프로토콜은 우리가 유일한 구현이라 심볼을 직접 만들어야
# 한다. 없으면 "relocation against ... in read-only section"으로 링크가 깨진다.
appmenu-server-protocol.h: protocol/appmenu.xml
	$(WAYLAND_SCANNER) server-header $< $@
appmenu-protocol.c: protocol/appmenu.xml
	$(WAYLAND_SCANNER) private-code $< $@

src/pokidee.o: src/pokidee.c wlr-layer-shell-unstable-v1-protocol.h appmenu-server-protocol.h
	$(CC) -c $< -g -Werror $(CFLAGS) -I. -DWLR_USE_UNSTABLE -o $@

appmenu-protocol.o: appmenu-protocol.c appmenu-server-protocol.h
	$(CC) -c $< -g -Werror $(CFLAGS) -I. -o $@

pokidee: src/pokidee.o appmenu-protocol.o
	$(CC) $^ -g -Werror $(CFLAGS) $(LDFLAGS) $(LIBS) -o $@

clean:
	rm -f pokidee src/pokidee.o appmenu-protocol.o appmenu-protocol.c \
		wlr-layer-shell-unstable-v1-protocol.h appmenu-server-protocol.h

.PHONY: all clean
