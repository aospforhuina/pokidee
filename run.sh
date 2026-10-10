#!/bin/sh
# VM에서 이것만 실행하면 된다:  ./run.sh
# 최신 코드 pull → 빌드 → 컴포지터 + Dock 실행.
set -e
ROOT=$(cd "$(dirname "$0")" && pwd)

git -C "$ROOT" pull --ff-only || echo "pull 실패 — 로컬 코드로 계속"
make -C "$ROOT/compositor"

cd "$ROOT/compositor"
exec ./pokidee -s "QT_QPA_PLATFORM=wayland /usr/lib/qt6/bin/qml $ROOT/shell/main.qml"
