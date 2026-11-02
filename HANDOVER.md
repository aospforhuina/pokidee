# Pokidee 인수인계 — 프로젝트 전체 맥락

새 세션에서 이 프로젝트를 이어받는 사람(사람이든 Claude든)이 **처음 10분 안에**
판단을 내릴 수 있게 하는 문서다. 세부 설계·실측값·함정 목록은 `plan.md`가 정본이고,
여기서는 **어디를 봐야 하는지와 다시 밟으면 안 되는 길**만 정리한다.

읽는 순서: **이 문서 → `CURRENT_STATUS.md` → `NEXT_STEPS.md` → `plan.md`(필요할 때)**

---

## 1. 무엇인가

**Pokidee = 나만의 Wayland 데스크톱 환경.** 두 프로세스로 되어 있다.

| | 무엇 | 언어 | 크기 |
|---|---|---|---|
| `compositor/` | wlroots 0.20.2 기반 컴포지터 (tinywl 포크) | C | `src/pokidee.c` 약 2,600줄 |
| `shell/` | Dock + 상단바 (macOS Mojave풍) | C++/QML | `main.cpp` + QML 6개 |

**목표는 macOS Mojave를 닮은 데스크톱이다.** 레퍼런스는 사용자가 Mac VM을 깔고
HiDPI를 끈 상태로 찍은 실제 스크린샷이고(`refs/mojave/screenshots/`, 저장소 밖),
색·크기는 **눈대중이 아니라 그 픽셀 실측값**이다. `shell/Theme.qml` 한 파일에 모여 있다.

**왜 만들고 있나:** 상용 데스크톱을 그대로 쓰는 대신, 창 관리와 셸의 동작을 전부
직접 정하는 것이 목적이다. 그래서 어디에도 기대지 않는다 — 아래 설계 원칙을 보라.

---

## 2. 구조 (이걸 모르면 코드가 안 읽힌다)

```
┌─ 컴포지터 (pokidee) ─────────────────────────────────────────┐
│  DRM/입력/wlroots                                            │
│  ├── xdg-shell 창 관리 (장식 3버튼·이동·리사이즈·최소/최대화) │
│  ├── layer-shell (셸이 화면에 붙는 토대)                      │
│  ├── zwlr_foreign_toplevel_management v1  ← 창 목록을 밀어줌  │
│  ├── org_kde_kwin_appmenu v1              ← 앱 메뉴 주소 밀어줌│
│  └── pokidee_session_v1                   ← 셸이 보내는 요청  │
└──────────────────────────────────────────────────────────────┘
        ▲ wl_display 연결 3개(창 목록·앱 메뉴·세션)   │
        │                                              ▼
┌─ 셸 (pokidee-shell) ─────────────────────────────────────────┐
│  Qt6/QML. Dock·TopBar는 layer surface.                       │
│  C++가 맡는 것: 앱 실행(QProcess), 창 목록, 앱 메뉴(D-Bus),    │
│                 세션 요청, 입력 영역 마스크, 아이콘 프로바이더 │
└──────────────────────────────────────────────────────────────┘
```

**핵심: 앱은 컴포지터에 내장하지 않는다.** 터미널도 설정 패널도 전부 별도
클라이언트다. 셸은 컴포지터가 광고하는 표준/자체 프로토콜만 보고 그린다.

**셸은 Wayland 연결을 클래스마다 따로 연다** (`WindowList`, `AppMenu`, `Session`).
하나로 합치는 게 옳아 보이지만 안 건드렸다 — Qt Wayland 내부 API를 피하려는
의도적 선택이고, 합치는 일은 어느 마일스톤의 요구도 아니다.

### 설계 원칙 (지키고 있다)

1. **셸은 전부 커스텀 드로잉이다.** `QtQuick.Controls`를 쓰지 않는다 —
   `Rectangle`/`Row`/`Text`(+ 필요하면 `Canvas`)만으로 그린다. 그래야 생김새가
   전부 우리 것이다. **이 규칙은 프로젝트 전역이다.**
2. **색·크기는 `shell/Theme.qml` 한 곳.** `main.qml`이 초기 프로퍼티로 주입한다.
   QML에 숫자를 직접 쓰면 실측값이 흩어진다.
3. **주석은 한국어.** 단 `compositor/src/pokidee.c`는 tinywl에서 물려받은 영어
   주석이 많다 — 파일의 지역 스타일을 따른다.
4. **layer surface는 첫 commit에서만 configure된다.** 그래서 표면 높이를 미리
   잡아 두고 입력을 마스크로 좁힌다 (TopBar의 `menuMaxHeight`, Dock의 `labelArea`).
   이 제약을 모르면 "메뉴가 왜 잘리지"에서 헤맨다.

---

## 3. 작업 방식 (이걸 어기면 왕복이 늘어난다)

### 검증은 VM tty1 하나뿐

```sh
# 사용자가 VM에서:
cd ~/pokidee && ./run.sh        # pull → 빌드 → 실행 → 로그 전송

# 어시스턴트가 SSH로 볼 수 있는 것 (읽기만):
ssh arch@arch.tail622efe.ts.net 'tail -60 /tmp/pokidee-run.log'   # 컴포지터
ssh arch@arch.tail622efe.ts.net 'tail -40 /tmp/dock.log'          # 셸
ssh arch@arch.tail622efe.ts.net 'pgrep -a pokidee; pgrep -a pokidee-shell'
```

- **화면과 키 입력·마우스는 사용자만 볼 수 있다.** 캡처 PNG를 읽는 것은 가능하다.
- **개발 기계에서 컴포지터는 빌드할 수 없다** (wlroots 0.20.2가 우분투에 없다).
  셸은 빌드된다 — `make -C shell`. QML 조각은 **그려볼 수도 있다**
  (`tools/qmlrender`, `plan.md`의 "개발 기계에서 미리 걸러낼 수 있는 것").
- 작업 흐름: **커밋 → 사용자가 VM에서 `git pull` → `./run.sh` → 사용자가 화면 확인.**
  어시스턴트가 VM의 파일을 밀어 넣는 경로는 막혀 있다(`scp`·원격 빌드 거부). 우회하지 말 것.

### Git

- **자주, 논리 단위로 커밋하고 자주 push한다.** 커밋 메시지는 한국어, 본문에
  무엇을·왜를 적는다.
- 모든 커밋 끝에 `Co-Authored-By: Claude Code <noreply@anthropic.com>`.

### 하지 않는 것

- **sudo를 요구하거나 대신 실행하지 않는다.** 필요한 명령은 사용자에게 알려준다.
- **막히면 우회하지 말고 즉시 사용자에게 묻는다.** (이 프로젝트에서 우회 시도는
  매번 시간을 버렸다.)
- **중첩 X11로 검증하자는 제안 금지.** 폐기된 접근이다. 다시 제안하지 않는다.
- 추측을 사실처럼 적지 않는다. 로그를 안 봤으면 "안 봤다"고 말한다.

---

## 4. 개발 이력 (요약 — 정본은 `plan.md`)

| | 내용 | 상태 |
|---|---|---|
| M1 | 기본 컴포지터 (표시·이동·리사이즈·키바인드) | ✅ |
| M2 | layer-shell | ✅ |
| M3 | Qt/QML 셸 (Dock·상단바) | ✅ |
| M4 | 창 장식 3버튼·최소/최대화·창 목록·애니메이션·HiDPI·멀티모니터 | ✅ |
| M5 | macOS풍 디자인 (실측 기반 외형) | 🔶 1차·2차 완료, 세부 항목 남음 |
| M6 | **셸이 컴포지터를 제어한다** | 🔶 1~3단계 완료, 4~6단계 남음 |

**M6이 지금이다.** 계획서는 `/home/ubuntu/.claude/plans/ancient-twirling-dream.md`
(승인된 계획, 저장소 밖이라 사라질 수 있다 — 요지는 `CURRENT_STATUS.md`에 옮겨 뒀다).
내용: 세션 프로토콜(`pokidee_session_v1`)로 로그아웃을 컴포지터에 부탁하고,
foreign-toplevel의 최소화·최대화 **요청**을 컴포지터가 청취하고, 그 위에 상단바
앱 이름 자리(합성 메뉴 Hide/Hide Others/Show All/Quit)를 세운다.

### 물려받은 함정 (전체 목록은 `plan.md`)

다시 밟으면 안 되는 것만 추려 둔다. **자세한 건 `plan.md`의 "겪은 함정"·"디버깅 기록".**

- **wlroots 매니저 리스너는 반드시 제거한다** — 빠뜨리면 매 종료마다 SIGABRT.
  `wlr_foreign_toplevel_handle_v1_destroy`는 `request_*` 리스너 리스트가 비어
  있기를 assert한다.
- **파이어폭스는 `xdg-decoration` 객체를 아예 만들지 않는다** (Mozilla WONTFIX).
  컴포지터가 장식을 붙이는 것은 **프로토콜상 불가능**하다. 재시도하지 말 것.
- **`button-layout`은 콜론 뒤가 오른쪽**이다 (macOS와 반대). VM 현재 값은
  `'minimize,maximize,close:'` = 왼쪽에 윈도우 순서.
- **런처가 띄운 앱에 셸의 layer-shell 통합이 상속된다** — `QProcessEnvironment`에서
  반드시 제거한다 (`shell/main.cpp`).
- **`wl_display_terminate`가 유일한 종료 경로다.** 창이 다 사라져도 `wl_display_run`은
  반환하지 않는다.
- **QML은 프로퍼티 읽기만 의존성으로 잡는다.** 함수 호출은 못 잡는다 → 목록은
  `Q_PROPERTY`로 내보낸다.
- **`run.sh`는 실패를 삼키면 안 된다** — 파이프라인에 `pipefail`, 단계마다 중단.
  (예전엔 옛 바이너리를 실행해서 "고친 게 반영이 안 됐다"로 보였다.)
- **1px 선은 픽셀에 맞춰 그려야 한다.** 소수점 위치에 그리면 두 줄로 번진다
  (2026-11-02 확인).

### 버린 접근 (다시 꺼내지 말 것)

- **중첩 X11 실행** — 폐기.
- **로그아웃을 `pkill`로** — 앱이 저장할 틈이 없다. M6에서 세션 프로토콜로 교체.
- **컴포지터가 파이어폭스에 우리 장식을 붙이기** — 프로토콜상 불가능 (§4 함정).
- **`QtQuick.Shapes` / `QtQuick.Controls` 도입** — Controls는 프로젝트 전역 금지,
  Shapes는 VM이 소프트웨어 렌더러라 미검증. 곡선이 필요하면 `Canvas`를 쓴다.

---

## 5. 문서 지도

| 문서 | 역할 |
|---|---|
| `README.md` | 사용자용 — 써보는 방법, 단축키, 저장소 구조 |
| `plan.md` | **설계 정본.** 마일스톤·픽셀 실측·함정·디버깅 기록·열린 항목 |
| `HANDOVER.md` | 이 문서 — 새 세션이 처음 읽는 맥락 |
| `CURRENT_STATUS.md` | 지금 어디까지 왔고 어디서 멈췄나 |
| `NEXT_STEPS.md` | 다음에 할 일 (검증 방법 포함) |
| `CODE_HEALTH.md` | 기술 부채·개선 목록 |
