#!/bin/bash
# VM에서 이것만 실행하면 된다:  ./run.sh
# 최신 코드 pull → 빌드 → 컴포지터 + Dock 실행 → 로그를 개발 기계로 전송.
#
# pull·빌드 출력을 화면에도 흘린다(tee). 예전에는 로그 파일로만 보내고 끝난 뒤에
# 통째로 cat했는데, 몇 분씩 걸리는 빌드 동안 화면이 아무것도 안 바뀌어서 멈춘
# 것과 구분이 안 됐다.
#
# pipefail이 필요한 이유: `... | tee`의 종료 상태는 tee의 것이라 파이프 안의
# 실패가 묻힌다 — 그래서 예전 코드는 tee를 피해 리다이렉트하고 상태를 따로
# 잡았다. pipefail을 켜면 파이프라인에서 실패한 쪽이 그대로 상태가 되므로
# 화면에 보여주면서도 실패를 놓치지 않는다.
set -o pipefail

ROOT=$(cd "$(dirname "$0")" && pwd)
LOG=/tmp/perennis-run.log

# Ctrl+C로 컴포지터를 끊어도 로그는 반드시 보낸다.
trap '"$ROOT/push-logs.sh"' EXIT
trap 'exit 130' INT TERM

# 이번 실행의 로그만 남긴다 — 지난 실행의 줄이 섞이면 원인을 잘못 짚는다.
: > "$LOG"

# 실패하면 이유를 화면에 남기고 멈춘다. 컴포지터를 띄우지 않는 게 핵심이다:
# 예전에는 실패를 삼키고 옛 바이너리를 실행해서, 화면에는 "고친 게 반영이 안
# 됐다"로만 보였다 (함정 #11).
fail() {
	echo
	echo "=== 중단: $1 실패 — 컴포지터를 띄우지 않는다 ==="
	echo "--- 로그 마지막 30줄 ($LOG) ---"
	tail -n 30 "$LOG"
	exit 1
}

echo "=== pull ==="
git -C "$ROOT" pull --ff-only 2>&1 | tee -a "$LOG" || fail "pull"

echo "=== build: compositor ==="
make -C "$ROOT/compositor" 2>&1 | tee -a "$LOG" || fail "컴포지터 빌드"

echo "=== build: shell ==="
make -C "$ROOT/shell" 2>&1 | tee -a "$LOG" || fail "셸 빌드"

echo "=== run (컴포지터 + Dock) ==="
cd "$ROOT/compositor"
# 이 VM의 가상 GPU(virtio-gpu)는 실제 화면(1920x1080)보다 작은 1280x800을 EDID의
# "최우선" 모드로 알려준다. 그래서 모드를 직접 지정한다. 실기에서는 지운다.
PERENNIS_OUTPUT_MODE=1920x1080 ./perennis -s "$ROOT/session.sh" 2>&1 | tee -a "$LOG"

echo
echo "=== 컴포지터 종료 ==="
echo "--- 로그 마지막 40줄 ($LOG) ---"
tail -n 40 "$LOG"
echo "--- 셸 로그 (/tmp/dock.log) ---"
tail -n 15 /tmp/dock.log 2>/dev/null
echo "--- 전체 로그: $LOG ---"
