#!/bin/sh
# 컴포지터 안에서 뜨는 것들. run.sh가 이걸 -s로 실행한다.
# 뭘 띄울지 바꾸고 싶으면 여기만 고치면 된다.
ROOT=$(cd "$(dirname "$0")" && pwd)

# 셸 (Dock + 상단바). 죽으면 /tmp/dock.log 에 이유가 남는다.
# QT_QUICK_BACKEND=software: VM엔 GPU가 없어서 EGL이 안 뜬다 → CPU로 그린다.
# QT_ASSUME_STDERR_HAS_CONSOLE=1: stderr가 파일이어도 Qt 로그를 stderr로 보내게.
# (layer-shell 활성화는 pokidee-shell이 main()에서 직접 처리한다.)
QT_QPA_PLATFORM=wayland QT_QUICK_BACKEND=software \
QT_ASSUME_STDERR_HAS_CONSOLE=1 \
	"$ROOT/shell/pokidee-shell" "$ROOT/shell/main.qml" >/tmp/dock.log 2>&1 &

# 디버깅용 터미널. dock 안 뜨면 여기서 cat /tmp/dock.log
foot
