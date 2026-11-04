PKG_CONFIG?=pkg-config

QT_PKGS=Qt6Core Qt6DBus Qt6Gui Qt6Qml Qt6Quick
WAYLAND_PKGS=wayland-client
# -fPIC/-pie: Qt6는 -reduce-relocations으로 빌드돼서, PIE가 아닌 실행 파일에서는
# QSocketNotifier 같은 클래스의 staticMetaObject 참조가 링크 단계에서 막힌다.
CXXFLAGS+=-std=c++20 -fPIC $(shell $(PKG_CONFIG) --cflags $(QT_PKGS) $(WAYLAND_PKGS))
LIBS=$(shell $(PKG_CONFIG) --libs $(QT_PKGS) $(WAYLAND_PKGS))

MOC?=$(shell $(PKG_CONFIG) --variable=libexecdir Qt6Core)/moc
WAYLAND_SCANNER?=$(shell $(PKG_CONFIG) --variable=wayland_scanner wayland-scanner)

FOREIGN_TOPLEVEL_XML=protocol/wlr-foreign-toplevel-management-unstable-v1.xml
FOREIGN_TOPLEVEL_H=wlr-foreign-toplevel-management-unstable-v1-client-protocol.h
FOREIGN_TOPLEVEL_C=wlr-foreign-toplevel-management-unstable-v1-protocol.c
FOREIGN_TOPLEVEL_O=wlr-foreign-toplevel-management-unstable-v1-protocol.o

# 컴포지터가 광고하는 우리 프로토콜. 컴포지터와 셸이 **같은 계약**을 쓰므로
# XML을 복사해 두지 않고 컴포지터 쪽 파일을 그대로 본다 — 복사본을 두면
# 한쪽만 고쳐도 조용히 갈라진다.
PERENNIS_APPMENU_XML=../compositor/protocol/perennis-appmenu-v1.xml
PERENNIS_APPMENU_H=perennis-appmenu-v1-client-protocol.h
PERENNIS_APPMENU_C=perennis-appmenu-v1-protocol.c
PERENNIS_APPMENU_O=perennis-appmenu-v1-protocol.o

# 반대 방향 — 셸이 컴포지터로 보내는 요청. 같은 이유로 같은 XML을 본다.
PERENNIS_SESSION_XML=../compositor/protocol/perennis-session-v1.xml
PERENNIS_SESSION_H=perennis-session-v1-client-protocol.h
PERENNIS_SESSION_C=perennis-session-v1-protocol.c
PERENNIS_SESSION_O=perennis-session-v1-protocol.o

all: perennis-shell

# 벤더링한 프로토콜에서 클라이언트 스텁을 만든다 (컴포지터 Makefile과 같은 방식).
$(FOREIGN_TOPLEVEL_H): $(FOREIGN_TOPLEVEL_XML)
	$(WAYLAND_SCANNER) client-header $< $@
$(FOREIGN_TOPLEVEL_C): $(FOREIGN_TOPLEVEL_XML)
	$(WAYLAND_SCANNER) private-code $< $@

$(PERENNIS_APPMENU_H): $(PERENNIS_APPMENU_XML)
	$(WAYLAND_SCANNER) client-header $< $@
$(PERENNIS_APPMENU_C): $(PERENNIS_APPMENU_XML)
	$(WAYLAND_SCANNER) private-code $< $@

$(PERENNIS_SESSION_H): $(PERENNIS_SESSION_XML)
	$(WAYLAND_SCANNER) client-header $< $@
$(PERENNIS_SESSION_C): $(PERENNIS_SESSION_XML)
	$(WAYLAND_SCANNER) private-code $< $@

# Q_OBJECT 때문에 moc가 필요하다.
main.moc: main.cpp
	$(MOC) $< -o $@

main.o: main.cpp main.moc $(FOREIGN_TOPLEVEL_H) $(PERENNIS_APPMENU_H) \
		$(PERENNIS_SESSION_H)
	$(CXX) -c main.cpp -g -Wall $(CXXFLAGS) -o $@

$(FOREIGN_TOPLEVEL_O): $(FOREIGN_TOPLEVEL_C) $(FOREIGN_TOPLEVEL_H)
	$(CC) -c $< -g -Wall $(shell $(PKG_CONFIG) --cflags $(WAYLAND_PKGS)) -o $@

$(PERENNIS_APPMENU_O): $(PERENNIS_APPMENU_C) $(PERENNIS_APPMENU_H)
	$(CC) -c $< -g -Wall $(shell $(PKG_CONFIG) --cflags $(WAYLAND_PKGS)) -o $@

$(PERENNIS_SESSION_O): $(PERENNIS_SESSION_C) $(PERENNIS_SESSION_H)
	$(CC) -c $< -g -Wall $(shell $(PKG_CONFIG) --cflags $(WAYLAND_PKGS)) -o $@

perennis-shell: main.o $(FOREIGN_TOPLEVEL_O) $(PERENNIS_APPMENU_O) \
		$(PERENNIS_SESSION_O)
	$(CXX) $^ -g -pie $(LIBS) -o $@

clean:
	rm -f perennis-shell main.o main.moc $(FOREIGN_TOPLEVEL_H) $(FOREIGN_TOPLEVEL_C) \
		$(FOREIGN_TOPLEVEL_O) $(PERENNIS_APPMENU_H) $(PERENNIS_APPMENU_C) \
		$(PERENNIS_APPMENU_O) $(PERENNIS_SESSION_H) $(PERENNIS_SESSION_C) \
		$(PERENNIS_SESSION_O)

.PHONY: all clean
