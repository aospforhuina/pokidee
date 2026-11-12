PKG_CONFIG?=pkg-config

# scenefx가 wlroots의 scene API를 통째로 대체한다 — 48개 심볼이 두 라이브러리에
# 모두 있어서 **링크 순서가 우선순위다.** scenefx를 앞에 둬야 scene 호출이
# scenefx 것으로 붙는다(반경·블러·그림자는 scenefx에만 있다).
PKGS=scenefx-0.5 "wlroots-0.20" wayland-server xkbcommon
CFLAGS_PKG_CONFIG!=$(PKG_CONFIG) --cflags $(PKGS)
CFLAGS+=$(CFLAGS_PKG_CONFIG)
LIBS!=$(PKG_CONFIG) --libs $(PKGS)

WAYLAND_SCANNER?=$(shell $(PKG_CONFIG) --variable=wayland_scanner wayland-scanner)

all: perennis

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

# 우리가 만든 프로토콜. 컴포지터가 유일한 구현이므로 여기에도 private-code가
# 필요하다 (layer-shell은 wlroots가 심볼을 갖고 있어서 헤더만으로 됐다).
perennis-appmenu-server-protocol.h: protocol/perennis-appmenu-v1.xml
	$(WAYLAND_SCANNER) server-header $< $@
perennis-appmenu-protocol.c: protocol/perennis-appmenu-v1.xml
	$(WAYLAND_SCANNER) private-code $< $@

# 셸이 보내는 요청만 있는 프로토콜. appmenu와 마찬가지로 우리가 유일한
# 구현이라 private-code가 필요하다.
perennis-session-server-protocol.h: protocol/perennis-session-v1.xml
	$(WAYLAND_SCANNER) server-header $< $@
perennis-session-protocol.c: protocol/perennis-session-v1.xml
	$(WAYLAND_SCANNER) private-code $< $@

src/perennis.o: src/perennis.c wlr-layer-shell-unstable-v1-protocol.h \
		appmenu-server-protocol.h perennis-appmenu-server-protocol.h \
		perennis-session-server-protocol.h src/titlebar-assets.h
	$(CC) -c $< -g -Werror $(CFLAGS) -I. -DWLR_USE_UNSTABLE -o $@

appmenu-protocol.o: appmenu-protocol.c appmenu-server-protocol.h
	$(CC) -c $< -g -Werror $(CFLAGS) -I. -o $@

perennis-appmenu-protocol.o: perennis-appmenu-protocol.c perennis-appmenu-server-protocol.h
	$(CC) -c $< -g -Werror $(CFLAGS) -I. -o $@

perennis-session-protocol.o: perennis-session-protocol.c perennis-session-server-protocol.h
	$(CC) -c $< -g -Werror $(CFLAGS) -I. -o $@

perennis: src/perennis.o appmenu-protocol.o perennis-appmenu-protocol.o \
		perennis-session-protocol.o
	$(CC) $^ -g -Werror $(CFLAGS) $(LDFLAGS) $(LIBS) -o $@

clean:
	rm -f perennis src/perennis.o appmenu-protocol.o appmenu-protocol.c \
		perennis-appmenu-protocol.o perennis-appmenu-protocol.c \
		perennis-session-protocol.o perennis-session-protocol.c \
		wlr-layer-shell-unstable-v1-protocol.h appmenu-server-protocol.h \
		perennis-appmenu-server-protocol.h perennis-session-server-protocol.h

.PHONY: all clean
