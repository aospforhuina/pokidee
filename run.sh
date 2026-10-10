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
./pokidee -s "$ROOT/session.sh" 2>&1 | tee -a "$LOG"

echo "=== 컴포지터 종료 ===" | tee -a "$LOG"
