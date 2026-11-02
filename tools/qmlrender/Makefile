# QML 조각 렌더러 (검증 도구). 제품 빌드에 들어가지 않는다.
#
#   make -C tools/qmlrender
#   QT_QPA_PLATFORM=offscreen QT_QUICK_BACKEND=software \
#       ./tools/qmlrender/qmlrender tip.qml /tmp/tip.png
PKG_CONFIG?=pkg-config

QT_PKGS=Qt6Gui Qt6Quick
# -fPIC/-pie: Qt6는 -reduce-relocations으로 빌드돼서 PIE가 아닌 실행 파일에서는
# staticMetaObject 참조가 링크 단계에서 막힌다 (shell/Makefile과 같은 이유).
CXXFLAGS+=-std=c++20 -fPIC $(shell $(PKG_CONFIG) --cflags $(QT_PKGS))
LIBS=$(shell $(PKG_CONFIG) --libs $(QT_PKGS))

all: qmlrender

qmlrender: main.o
	$(CXX) $^ -g -pie $(LIBS) -o $@

main.o: main.cpp
	$(CXX) -c main.cpp -g -Wall $(CXXFLAGS) -o $@

clean:
	rm -f qmlrender main.o

.PHONY: all clean
