#!/bin/sh
# 최근 실행 로그를 메인컴 ~/logs/pokidee/<시각>/ 로 보낸다.
# run.sh가 컴포지터 종료 후 자동 호출하고, 단독 실행해도 된다.
MAIN=${MAIN:-arch@100.118.148.101} # VM이 SSH로 접속하는 메인컴 (tailscale IP)
DEST="logs/pokidee/$(date +%Y%m%d-%H%M%S)"

ssh "$MAIN" "mkdir -p $DEST" || {
	echo "로그 전송 실패 — 메인컴($MAIN) 접속 불가?" >&2
	exit 0
}

scp /tmp/pokidee-run.log "$MAIN:$DEST/pokidee-run.log" >/dev/null || true
if [ -f /tmp/dock.log ]; then
	scp /tmp/dock.log "$MAIN:$DEST/dock.log" >/dev/null || true
fi

echo "로그 전송됨 → 메인컴 ~/$DEST/"
