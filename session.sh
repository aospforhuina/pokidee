#!/bin/sh
# 컴포지터 안에서 뜨는 것들. run.sh가 이걸 -s로 실행한다.
# 뭘 띄울지 바꾸고 싶으면 여기만 고치면 된다.
ROOT=$(cd "$(dirname "$0")" && pwd)

# 셸 (Dock + 상단바). 죽으면 /tmp/dock.log 에 이유가 남는다.
#
# QT_QUICK_BACKEND=opengl: 셰이더(ShaderEffect·MultiEffect)를 쓰려면 GL 백엔드여야
# 한다. 예전에는 software였다 — "VM엔 GPU가 없어서 EGL이 안 뜬다"고 판단했는데
# **그 판단이 틀렸다.** 컴포지터는 이미 llvmpipe로 GLES2 렌더러를 돌리고 있다
# (/tmp/perennis-run.log: "Using OpenGL ES 3.2 Mesa" / "GL renderer: llvmpipe" /
# "Created GL FBO for buffer 1920x1080"). GPU가 없어서 못 하는 것은 하드웨어
# 가속이지 GL 자체가 아니다. GL을 못 얻으면 Qt가 알아서 software로 내려간다.
#
# QT_ASSUME_STDERR_HAS_CONSOLE=1: stderr가 파일이어도 Qt 로그를 stderr로 보내게.
# (layer-shell 활성화는 perennis-shell이 main()에서 직접 처리한다.)
QT_QPA_PLATFORM=wayland QT_QUICK_BACKEND=opengl \
QT_ASSUME_STDERR_HAS_CONSOLE=1 \
	"$ROOT/shell/perennis-shell" "$ROOT/shell/main.qml" >/tmp/dock.log 2>&1 &
