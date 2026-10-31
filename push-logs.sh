#!/bin/sh
# 최근 실행 로그를 메인컴 ~/logs/pokidee/<시각>/ 로 보낸다.
# run.sh가 컴포지터 종료 후 자동 호출하고, 단독 실행해도 된다.
MAIN=${MAIN:-arch@100.118.148.101} # VM이 SSH로 접속하는 메인컴 (tailscale IP)
DEST="logs/pokidee/$(date +%Y%m%d-%H%M%S)"

# ConnectTimeout이 없으면 메인컴이 꺼져 있을 때 TCP 타임아웃까지 매달린다 —
# run.sh의 EXIT 트랩으로 불리므로 그동안 셸이 끝나지 않은 것처럼 보인다.
# BatchMode는 암호를 물어보지 않게 한다 (물어볼 사람이 없는 자리다).
SSH_OPTS="-o ConnectTimeout=5 -o BatchMode=yes -o StrictHostKeyChecking=accept-new"

# shellcheck disable=SC2086
ssh $SSH_OPTS "$MAIN" "mkdir -p $DEST" || {
	echo "로그 전송 실패 — 메인컴($MAIN) 접속 불가? (로그는 /tmp/pokidee-run.log 에 있다)" >&2
	exit 0
}

# shellcheck disable=SC2086
scp $SSH_OPTS /tmp/pokidee-run.log "$MAIN:$DEST/pokidee-run.log" >/dev/null || true
if [ -f /tmp/dock.log ]; then
	# shellcheck disable=SC2086
	scp $SSH_OPTS /tmp/dock.log "$MAIN:$DEST/dock.log" >/dev/null || true
fi

echo "로그 전송됨 → 메인컴 ~/$DEST/"
