#!/bin/sh
# 함정 재밟기 게이트 sh 래퍼. pre-commit에서 호출한다.
#
# 개발 머신(ubuntu)은 python3이 있어야 동작한다. 없으면 조용히 건너뛴다 —
# 컴포지터 빌드를 pkg-config로 가드는 것과 같은 관용이다(의존성이 없으면 커밋을
# 막지 않는다). python3만으로 돌며 node/외부 의존성은 요구하지 않는다.
#
# 사용법:
#   tools/pitfall_gate.sh          # staged diff 검사, hard 위반 시 exit 1
#   tools/pitfall_gate.sh --check  # 게이트 자체가 동작하는지 검증 (exit 2면 고장)
ROOT=$(git rev-parse --show-toplevel) || exit 1

GATE="$ROOT/tools/pitfall_gate.py"

command -v python3 >/dev/null 2>&1 || {
	echo "pitfall_gate: python3 없음 — 게이트 건너뜀" >&2
	exit 0
}

if [ "$1" = "--check" ]; then
	exec python3 "$GATE" --check
fi

exec python3 "$GATE"