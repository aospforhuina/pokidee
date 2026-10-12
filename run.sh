#!/bin/sh
# VM에서 이것만 실행하면 된다:  ./run.sh
# 최신 코드 pull → 빌드 → 컴포지터 + Dock 실행 → 로그를 메인컴으로 전송.
ROOT=$(cd "$(dirname "$0")" && pwd)
LOG=/tmp/pokidee-run.log

# Ctrl+C로 컴포지터를 끊어도 로그는 반드시 보낸다.
trap '"$ROOT/push-logs.sh"' EXIT
trap 'exit 130' INT TERM

: > "$LOG"

{
	echo "=== pull ==="
	git -C "$ROOT" pull --ff-only || echo "pull 실패 — 로컬 코드로 계속"
	echo "=== build ==="
	make -C "$ROOT/compositor"
	make -C "$ROOT/shell"
	echo "=== run ==="
} 2>&1 | tee -a "$LOG"

cd "$ROOT/compositor"
# 이 VM의 가상 GPU(bochs)는 실제 화면(1920x1080)보다 작은 1280x800을 EDID의
# "최우선" 모드로 알려준다. 그래서 모드를 직접 지정한다. 실기에서는 지운다.
POKIDEE_OUTPUT_MODE=1920x1080 ./pokidee -s "$ROOT/session.sh" 2>&1 | tee -a "$LOG"

echo "=== 컴포지터 종료 ===" | tee -a "$LOG"
