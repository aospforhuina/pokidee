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
POKIDEE_APPMENU_XML=../compositor/protocol/pokidee-appmenu-v1.xml
POKIDEE_APPMENU_H=pokidee-appmenu-v1-client-protocol.h
POKIDEE_APPMENU_C=pokidee-appmenu-v1-protocol.c
POKIDEE_APPMENU_O=pokidee-appmenu-v1-protocol.o

# 반대 방향 — 셸이 컴포지터로 보내는 요청. 같은 이유로 같은 XML을 본다.
POKIDEE_SESSION_XML=../compositor/protocol/pokidee-session-v1.xml
POKIDEE_SESSION_H=pokidee-session-v1-client-protocol.h
POKIDEE_SESSION_C=pokidee-session-v1-protocol.c
POKIDEE_SESSION_O=pokidee-session-v1-protocol.o

all: pokidee-shell

# 벤더링한 프로토콜에서 클라이언트 스텁을 만든다 (컴포지터 Makefile과 같은 방식).
$(FOREIGN_TOPLEVEL_H): $(FOREIGN_TOPLEVEL_XML)
	$(WAYLAND_SCANNER) client-header $< $@
$(FOREIGN_TOPLEVEL_C): $(FOREIGN_TOPLEVEL_XML)
	$(WAYLAND_SCANNER) private-code $< $@

$(POKIDEE_APPMENU_H): $(POKIDEE_APPMENU_XML)
	$(WAYLAND_SCANNER) client-header $< $@
$(POKIDEE_APPMENU_C): $(POKIDEE_APPMENU_XML)
	$(WAYLAND_SCANNER) private-code $< $@

$(POKIDEE_SESSION_H): $(POKIDEE_SESSION_XML)
	$(WAYLAND_SCANNER) client-header $< $@
$(POKIDEE_SESSION_C): $(POKIDEE_SESSION_XML)
	$(WAYLAND_SCANNER) private-code $< $@

# Q_OBJECT 때문에 moc가 필요하다.
main.moc: main.cpp
	$(MOC) $< -o $@

main.o: main.cpp main.moc $(FOREIGN_TOPLEVEL_H) $(POKIDEE_APPMENU_H) \
		$(POKIDEE_SESSION_H)
	$(CXX) -c main.cpp -g -Wall $(CXXFLAGS) -o $@

$(FOREIGN_TOPLEVEL_O): $(FOREIGN_TOPLEVEL_C) $(FOREIGN_TOPLEVEL_H)
	$(CC) -c $< -g -Wall $(shell $(PKG_CONFIG) --cflags $(WAYLAND_PKGS)) -o $@

$(POKIDEE_APPMENU_O): $(POKIDEE_APPMENU_C) $(POKIDEE_APPMENU_H)
	$(CC) -c $< -g -Wall $(shell $(PKG_CONFIG) --cflags $(WAYLAND_PKGS)) -o $@

$(POKIDEE_SESSION_O): $(POKIDEE_SESSION_C) $(POKIDEE_SESSION_H)
	$(CC) -c $< -g -Wall $(shell $(PKG_CONFIG) --cflags $(WAYLAND_PKGS)) -o $@

pokidee-shell: main.o $(FOREIGN_TOPLEVEL_O) $(POKIDEE_APPMENU_O) \
		$(POKIDEE_SESSION_O)
	$(CXX) $^ -g -pie $(LIBS) -o $@

clean:
	rm -f pokidee-shell main.o main.moc $(FOREIGN_TOPLEVEL_H) $(FOREIGN_TOPLEVEL_C) \
		$(FOREIGN_TOPLEVEL_O) $(POKIDEE_APPMENU_H) $(POKIDEE_APPMENU_C) \
		$(POKIDEE_APPMENU_O) $(POKIDEE_SESSION_H) $(POKIDEE_SESSION_C) \
		$(POKIDEE_SESSION_O)

.PHONY: all clean
