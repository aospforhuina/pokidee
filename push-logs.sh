#!/bin/sh
# 최근 실행 로그를 개발 기계 ~/logs/perennis/<시각>/ 로 보낸다.
# run.sh가 컴포지터 종료 후 자동 호출하고, 단독 실행해도 된다.
#
# 개발 기계는 VM이 아니라 **우분투 상자**다 (2026-10 무렵 옮겼다). 예전 값
# (arch@100.118.148.101)은 그 전의 메인컴이라 지금은 아무도 없다 — 거기로
# 보내려다 매번 실패했다.
MAIN=${MAIN:-ubuntu@ubuntu.tail622efe.ts.net} # tailscale 이름
DEST="logs/perennis/$(date +%Y%m%d-%H%M%S)"

# ConnectTimeout이 없으면 개발 기계가 꺼져 있을 때 TCP 타임아웃까지 매달린다 —
# run.sh의 EXIT 트랩으로 불리므로 그동안 셸이 끝나지 않은 것처럼 보인다.
# BatchMode는 암호를 물어보지 않게 한다 (물어볼 사람이 없는 자리다).
SSH_OPTS="-o ConnectTimeout=5 -o BatchMode=yes -o StrictHostKeyChecking=accept-new"

# shellcheck disable=SC2086
ssh $SSH_OPTS "$MAIN" "mkdir -p $DEST" || {
	echo "로그 전송 실패 — 개발 기계($MAIN) 접속 불가? (로그는 /tmp/perennis-run.log 에 있다)" >&2
	exit 0
}

# shellcheck disable=SC2086
scp $SSH_OPTS /tmp/perennis-run.log "$MAIN:$DEST/perennis-run.log" >/dev/null || true
if [ -f /tmp/dock.log ]; then
	# shellcheck disable=SC2086
	scp $SSH_OPTS /tmp/dock.log "$MAIN:$DEST/dock.log" >/dev/null || true
fi

echo "로그 전송됨 → 개발 기계 ~/$DEST/"
