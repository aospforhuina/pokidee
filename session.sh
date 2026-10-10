#!/bin/sh
# 컴포지터 안에서 뜨는 것들. run.sh가 이걸 -s로 실행한다.
# 뭘 띄울지 바꾸고 싶으면 여기만 고치면 된다.
ROOT=$(cd "$(dirname "$0")" && pwd)

# Dock (layer-shell). 죽으면 /tmp/dock.log 에 이유가 남는다.
#
# QT_WAYLAND_SHELL_INTEGRATION=layer-shell: 필수. layer-shell-qt의 QML 모듈은
#   useLayerShell()을 QGuiApplication 생성 이후에 호출해서 실패한다
#   ("Unable to set QT_WAYLAND_SHELL_INTEGRATION=layer-shell").
#   그래서 여기서 직접, 프로세스 생성 전에 넣어준다.
# QT_QUICK_BACKEND=software: VM엔 GPU가 없어서 EGL이 안 뜬다 → CPU로 그린다.
QT_QPA_PLATFORM=wayland \
QT_WAYLAND_SHELL_INTEGRATION=layer-shell \
QT_QUICK_BACKEND=software \
WAYLAND_DEBUG=1 \
	/usr/lib/qt6/bin/qml "$ROOT/shell/main.qml" >/tmp/dock.log 2>&1 &

# 디버깅용 터미널. dock 안 뜨면 여기서 cat /tmp/dock.log
foot
