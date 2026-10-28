#!/bin/sh
# VM에서 이것만 실행하면 된다:  ./run.sh
# 최신 코드 pull → 빌드 → 컴포지터 + Dock 실행 → 로그를 메인컴으로 전송.
ROOT=$(cd "$(dirname "$0")" && pwd)
LOG=/tmp/pokidee-run.log

# Ctrl+C로 컴포지터를 끊어도 로그는 반드시 보낸다.
trap '"$ROOT/push-logs.sh"' EXIT
trap 'exit 130' INT TERM

: > "$LOG"

# pull·빌드가 실패하면 컴포지터를 아예 띄우지 않는다. 예전에는 실패를 삼키고
# 옛 바이너리를 실행해서, 화면에는 "고친 게 반영이 안 됐다"로만 보였다 (함정 #11).
#
# tee에 물리지 않고 리다이렉트하는 이유: `{ ...; } | tee`의 종료 상태는 tee의
# 것이므로 파이프 안의 exit 1이 스크립트를 멈추지 못한다. 상태를 직접 잡는다.
status=0
{
	echo "=== pull ==="
	git -C "$ROOT" pull --ff-only || exit 1
	echo "=== build ==="
	make -C "$ROOT/compositor" || exit 1
	make -C "$ROOT/shell" || exit 1
	echo "=== run ==="
} > "$LOG" 2>&1 || status=$?
cat "$LOG"

if [ "$status" -ne 0 ]; then
	echo "=== 중단: pull 또는 빌드 실패 (위 로그 참고) ===" | tee -a "$LOG"
	exit 1
fi

cd "$ROOT/compositor"
# 이 VM의 가상 GPU(bochs)는 실제 화면(1920x1080)보다 작은 1280x800을 EDID의
# "최우선" 모드로 알려준다. 그래서 모드를 직접 지정한다. 실기에서는 지운다.
POKIDEE_OUTPUT_MODE=1920x1080 ./pokidee -s "$ROOT/session.sh" 2>&1 | tee -a "$LOG"

echo "=== 컴포지터 종료 ===" | tee -a "$LOG"
