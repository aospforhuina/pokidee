#!/usr/bin/env python3
"""함정 재밟기 자동 게이트 — 의존성 0, 표준 라이브러리만.

staged diff의 "추가된(+)" 라인만 검사해 과거 반복된 함정을 잡는다.
문서(docs/pitfalls.md)에 있어도 모델이 또 밟는 것을 막는 게 목적이다.

검사 규칙:
  #8  (hard) QML 바인딩에 main.cpp의 Q_INVOKABLE 밖 함수 호출을 쓰면 차단
              -> "프로퍼티로 내보내야 함"
  #20 (hard) wl_signal_add 추가 시 같은 파일에서 해제(wl_list_remove) 없음
  #18 (hard) D-Bus 시그널 인자 타입을 variant(QDBusVariant)에서 비variant로 축소
  #17 (warn) xdg_toplevel map/unmap에서 `mapped` 가드를 제거한 흔적
  #7  (warn) wl_list_insert 신규 사용 (맨 앞에 넣는다는 함정)

위반이 hard면 exit 1(커밋 차단), warn이면 exit 0(통과)하되 메시지를 출력한다.

사용법:
  pitfall_gate.py            # git diff --cached 로부터 읽음
  pitfall_gate.py --check    # 위험이 있으면 exit 2 (검증용, 아무 것도 안 고침)
"""
import re
import subprocess
import sys

# --- main.cpp의 Q_INVOKABLE 로부터 화이트리스트를 동적으로 뽑는 대신,
# 함수 호출을 바인딩에 쓰는 것이 항상 문제라는 원칙에 기대지 않고,
# "이미 프로퍼티로 내보내는 것"을 허용하기 위해 이 목록을 유지한다.
# (소스이자 정본은 shell/main.cpp. 새 Q_INVOKABLE을 추가하면 여기도 갱신.
#  단, 이 목록의 함수는 호출이 허용된다는 뜻이고, 바인딩에 쓰는 게 옳다는
#  뜻은 아니다 — 함수 호출이 의존성으로 안 잡히는 건 그대로다.)
QML_INVOKABLE = {
    # 강제로 허용할 것이 있으면 여기 추가
}

# QML 파일 확장자
QML_EXTS = {".qml"}

def _staged_diff():
    try:
        out = subprocess.run(
            ["git", "diff", "--cached", "--", "*.qml", "*.c", "*.cpp", "*.h"],
            capture_output=True, text=True, check=True).stdout
    except FileNotFoundError:
        print("pitfall_gate: git 없음 — 건너뛴다", file=sys.stderr)
        return {}
    return _added_lines(None, out)

def _added_lines(path, text):
    """diff 텍스트에서 특정 파일의 추가된 '+' 라인만 추출."""
    files = {}
    cur = None
    for line in text.splitlines():
        if line.startswith("+++ b/"):
            cur = line[6:]
            files.setdefault(cur, [])
        elif line.startswith("@@") and cur is not None:
            continue
        elif line.startswith("+") and not line.startswith("+++") and cur is not None:
            files[cur].append(line[1:])
        elif line.startswith("-") and cur is not None:
            continue
    return {p: l for p, l in files.items() if l}

def _is_qml(path):
    return any(path.endswith(e) for e in QML_EXTS)

# --- 검사 함수들 ---------------------------------------------------------

def check_qml_invokable(path, lines, findings):
    """함정 #8: QML 바인딩 안에서 허용 밖 함수 호출. (hard)"""
    if not _is_qml(path):
        return
    # `something` : `xxx()`  — 바인딩에 함수 호출
    binding_call = re.compile(r"^\s*\w+\s*:\s*(?:root\.)?(\w+)\(\)")
    for i, ln in enumerate(lines):
        m = binding_call.match(ln)
        if m and m.group(1) not in QML_INVOKABLE:
            findings.append({
                "sev": "hard",
                "pit": "#8",
                "where": f"{path}:+{i+1}",
                "msg": (f"QML 바인딩에서 함수 호출({m.group(1)}())는 의존성으로 "
                        "안 잡힌다. 프로퍼티로 내보내라 (함정 #8, 3회 반복). "
                        "docs/coding-rules.md 1절."),
            })

def check_signal_add(path, lines, findings):
    """함정 #20: wl_signal_add 추가 시 해제 없음. (hard)"""
    if not path.endswith(".c"):
        return
    adds = [ln for ln in lines if "wl_signal_add" in ln]
    if not adds:
        return
    removes = [ln for ln in lines if "wl_list_remove" in ln]
    # 같은 diff 안에서도 해제가 함께 있으면 안전으로 본다
    if not removes:
        findings.append({
            "sev": "hard",
            "pit": "#20",
            "where": f"{path}:+?",
            "msg": ("wl_signal_add를 추가하면 그 리스너 해제(wl_list_remove)도 "
                    "같이 하라 — 안 하면 종료 시 wlroots가 assert로 죽는다 "
                    "(함정 #2·#20)."),
        })

def check_no_signal_args(path, lines, findings):
    """함정 #18: dbusmenu Event를 asyncCall로 보내되, variant 겉감쌈이 누락된
    경우를 잡는다. (hard) — 4번째 인자(id, event, data, timestamp)의 data가
    variant여야 한다. 올바른 용법은 QVariant::fromValue(QDBusVariant(...)).
    이를 QVariant(int) 등 variant 아닌 것으로 바꾸면 조용히 죽는다."""
    if not path.endswith(".cpp"):
        return
    # `asyncCall("Event", ..., <4번째>, ...)` 형태에서 데이터 인자를 검사한다.
    # 4번째 인자(콤마 4개째)가 QDBusVariant 감쌈이 아닌 QVariant(숫자) 등이면 위반.
    eventline = re.compile(r'asyncCall\(\s*"Event"')
    has_variantwrap = re.compile(r'QDBusVariant')
    for i, ln in enumerate(lines):
        if not eventline.search(ln):
            continue
        # 같은 라인 계열(다음 +라인까지)에서 variant 감쌈이 있는지 본다
        block = "\n".join(lines[i:i+3])
        if "QVariant" in block and "QDBusVariant" not in block:
            findings.append({
                "sev": "hard",
                "pit": "#18",
                "where": f"{path}:+{i+1}",
                "msg": ("dbusmenu Event는 data 인자가 variant('v')다 — "
                        "QVariant::fromValue(QDBusVariant(...)) 로 감싸야 앱 슬롯에 "
                        "닿는다. variant 없이 QVariant(int)를 보내면 조용히 죽는다 "
                        "(함정 #18)."),
            })

def check_mapped_removed(path, lines, findings):
    """함정 #17: map/unmap 경로에서 mapped 가드 제거. (warn)"""
    if not path.endswith(".c"):
        return
    for ln in lines:
        if "mapped" in ln and ("if" in ln or "return" in ln):
            findings.append({
                "sev": "warn",
                "pit": "#17",
                "where": f"{path}:+?",
                "msg": ("`mapped` 가드를 다루는 라인이 들어왔다. map 전 창 "
                        "활성화 시 죽지 않도록 가드를 지켰는지 확인 (함정 #17)."),
            })

def check_list_insert(path, lines, findings):
    """함정 #7: wl_list_insert 신규 사용. (warn)"""
    if not path.endswith(".c"):
        return
    for ln in lines:
        if "wl_list_insert" in ln:
            findings.append({
                "sev": "warn",
                "pit": "#7",
                "where": f"{path}:+?",
                "msg": ("wl_list_insert는 맨 앞에 넣는다 — toplevels.prev가 가장 "
                        "오래된 포커스(함정 #7). 의도한 순서인지 확인."),
            })

CHECKS = [
    check_qml_invokable,
    check_signal_add,
    check_no_signal_args,
    check_mapped_removed,
    check_list_insert,
]

def main():
    check_only = "--check" in sys.argv
    if check_only:
        # 검증 모드: 실제로 위반 사례 하나를 넣고 동작 확인
        print("pitfall_gate: --check 검증 모드")
        dummy = ["width: 42", "menus: root.windowItems()"]
        fake = []
        check_qml_invokable("shell/Fake.qml", dummy, fake)
        if fake:
            print(f"  OK — 함수 호출 감지됨: {fake[0]['msg']}")
        else:
            print("  FAIL — 함수 호출을 못 잡았다")
            return 2
        return 0

    diff = _staged_diff()
    findings = []
    for path, lines in diff.items():
        for chk in CHECKS:
            chk(path, lines, findings)

    hard = [f for f in findings if f["sev"] == "hard"]
    warns = [f for f in findings if f["sev"] != "hard"]

    for f in hard + warns:
        print(f"[{f['sev'].upper()}] 함정 {f['pit']} — {f['where']}: {f['msg']}")

    if hard:
        print("\n커밋 차단 — 위 하드 위반을 고치고 다시 시도.")
        print("(정말 통과해야 하면 git commit --no-verify — run.sh 같은 우회")
        return 1
    if warns:
        print("\n경고만 있음 — 커밋은 진행 (스스로 확인할 것).")
    else:
        print("pitfall_gate: 위반 없음.")
    return 0

if __name__ == "__main__":
    sys.exit(main())