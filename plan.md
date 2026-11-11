# Perennis 구현 계획 · 상세

사용자용 요약은 [README.md](README.md). 이 문서는 설계 결정, 구현 상세, 검증
방법, 앞으로 할 일을 담는다.

**최종 갱신: 2026-11-10**

## 왜 이걸 하는가

KDE 디자인에 만족하지 못해 **직접 UI/UX를 정하는 Wayland 데스크톱 환경**을
만든다. 컴포지터를 백지에서 짜는 건 비현실적이라 **wlroots**를 기반으로 한다.

전략: **동작하는 최소 컴포지터를 먼저 만들고, 그 위에 디자인을 나중에 씌운다.**

디자인 종속성 배제 원칙: 어떤 툴킷도 UI 외형을 강제하면 안 된다. 그래서 셸은
**Qt/QML 100% 커스텀 드로잉**(스톡 위젯 0개, Qt는 폰트·GL·애니메이션 엔진으로만)
으로 만든다.

## 확정된 결정

| 항목 | 결정 | 근거 |
|---|---|---|
| 컴포지터 코어 | **C**, wlroots 0.20.2, tinywl 포크 | |
| UI 셸 | 별도 Wayland 클라이언트 + layer-shell, Qt6/QML 100% 커스텀 | |
| 개발 / 테스트 | 메인컴 = 코드·git / **VM tty1 = 검증** | |
| 코드 동기화 | git (VM이 pull) | |
| seat 관리 | seatd 데몬 (VM) | |
| 트리거 | `Alt+F9` 최소화, `Alt+F10` 최대화, `Alt+F2` 순환(최소화 복원 포함) | 조작 UI가 없으면 검증 자체가 불가 |
| 타이틀바 텍스트 | **넣지 않음** (색 막대 + 버튼 3개만) | wlroots에 텍스트 렌더 API가 없음 |
| 애니메이션 | **위치 슬라이드만** (페이드 아님) | `wlr_scene_rect`에 opacity가 없다(버퍼에만 있음) → 타이틀바가 페이드에서 빠져 어색해짐 |
| CSD 클라이언트 | **항상 `SERVER_SIDE` 강제** | 요청은 선호일 뿐이고 `set_mode`는 컴포지터 결정. 창마다 모양이 달라지는 걸 막는다 |
| 출력 모드 | `PERENNIS_OUTPUT_MODE=WxH` 환경변수, 없으면 EDID 최우선 | VM의 bochs가 실제 화면(1920x1080)보다 작은 1280x800을 "최우선"으로 알려준다 |
| 내장 앱 | **컴포지터에 넣지 않는다** — 터미널·설정은 별도 클라이언트 | 컴포지터 코드 비대화 방지 |
| XWayland | **범위 제외** | Firefox가 Wayland 네이티브. X11 surface 핸들러 일습을 새로 만들어야 해서 M4에서 가장 큼 |

## 검증 전략 — VM tty1 하나뿐

**중첩 X11 실행은 폐기됐다 (사용자 지시).** 메인컴 Xorg에 DRI3/MIT-SHM이 없어
`Failed to create allocator`로 즉사하고, 실제 DRM/seat 경로도 검증하지 못한다.
**다시 제안하지 않는다.**

검증은 VM tty1 루프로만 한다:

```sh
cd ~/perennis && ./run.sh
```

사용자가 실행하고, 메인컴에서 SSH로 `/tmp/perennis-run.log`·`/tmp/dock.log`를
읽는다. **키보드·마우스 동작은 직접 볼 수 없으므로 사용자 확인이 필수다.**
headless 백엔드는 기동 확인(무크래시)에만 쓴다.

⚠️ Proxmox 콘솔이 기능키를 가로챈다 — **`Alt+F1`은 VM까지 도달하지 않는다(실측).**
키바인드는 도달이 확인된 키로 고른다 (`Alt+F9`, `Alt+F10` 확인됨).

### 진단 도구 (실제로 쓴 것)

```sh
# 크래시 원인 — 백트레이스보다 assert 메시지가 훨씬 빠르다
coredumpctl list
coredumpctl dump <PID> | strings | grep -iE "assert|perennis\.c"

# kate 같은 앱이 어떤 환경으로 떴는지
tr '\0' '\n' < /proc/$(pgrep -x kate | head -1)/environ | grep QT_WAYLAND
```

### 개발 기계에서 미리 걸러낼 수 있는 것 (2026-10-31, Qt6 설치 후)

개발 기계에도 Qt6 6.4가 깔려서 **커밋하기 전에 컴파일까지 해볼 수 있다.** 다만
VM은 6.12라 버전이 다르다 — 여기서 통과해도 VM에서 깨질 수 있고, 그 반대도 있다
(`pragma ComponentBehavior`는 6.5+, VM에서만 유효).

```sh
# 셸·픽스처 컴파일 (컴포지터는 못 한다 — wlroots 0.20.2가 우분투에 없다)
make -C shell && make -C tools/menufixture

# QML 문법만 볼 때 (import와 무관하게 파싱은 한다)
qmlformat shell/TopBar.qml > /dev/null

# QML 의미 검사 — LayerShell만 못 읽는다 (아래 표 참고)
qmllint -I /usr/lib/x86_64-linux-gnu/qt6/qml shell/*.qml
```

**의미 검사(qmllint)도 개발 기계에서 돌지만 LayerShell을 못 읽는다** — 우분투에는
`org.kde.layershell`이 없어서(그건 KDE의 layer-shell-qt다) 그 줄마다 경고가 하나씩
더 붙는다. 실제로 나오는 경고는 세 가지뿐이고 **전부 정상이다**:

| 종류 | 개수 | 뜻 |
|---|---|---|
| `Property "X" not found on type "QObject"` | 88 | `theme`·`apps`가 `QtObject` 타입이라 나온다 |
| `Unqualified access` | 20 | 컨텍스트 프로퍼티(`windowMask`·`launcher`·`windows`·`appMenu`)와 LayerShell 줄 |
| `no property "layer" exists` / `LayerShell is not resolved` | 18 | LayerShell 모듈이 없어서 |

**VM에는 둘 다 있으므로 LayerShell 줄까지 검사된다** — 새 QML을 크게 고쳤을 때만
VM에서 한 번 더 돌린다:

```sh
ssh arch@arch.tail622efe.ts.net \
  'cd ~/perennis/shell && /usr/lib/qt6/bin/qmllint -I /usr/lib/qt6/qml *.qml'
```

**기준선(VM, 7ec05b6): 경고 92개** (`missing-property` 85 + `unqualified` 7).
**새 종류의 경고가 나오면 그게 진짜다.**

**화면도 미리 볼 수 있다 (2026-11-02, `tools/qmlrender`).** 셸의 QML 조각 대부분은
QtQuick만 쓴다 — LayerShell을 import하는 것은 세 창(Dock·TopBar·About)뿐이고, 그
안의 조각(말풍선·드롭다운 패널·버튼)은 Rectangle/Text/Canvas다. 그 조각을 별도
QML 파일로 떠서 오프스크린으로 그리면 **VM에 가기 전에 픽셀 값을 볼 수 있다.**
VM과 같은 조건으로 돌리는 것이 핵심이다 (`QT_QUICK_BACKEND=software` — VM에는
GPU가 없어 셸이 소프트웨어 렌더러로 그린다).

```sh
make -C tools/qmlrender
QT_QPA_PLATFORM=offscreen QT_QUICK_BACKEND=software \
  ./tools/qmlrender/qmlrender tools/qmlrender/label-example.qml /tmp/label.png
```

폰트가 달라서(개발 기계에 Pretendard가 없다) 글자 폭에 따라 달라지는 것은 VM에서
다시 봐야 하지만, **도형·선 굵기·정렬은 그대로 재현된다** — 1px 선이 0,0,0 /
192,192,192로 나오는 것까지 레퍼런스와 일치하는 것을 확인했다.

## 환경 사실 (실측)

- pkg-config 이름은 **`wlroots-0.20`** (`wlroots` 아님)
- **소스 정본: `https://gitlab.freedesktop.org/wlroots/wlroots.git` (tag `0.20.2`)**
  ⚠️ GitHub `swaywm/wlroots`는 2022년 archived — 낡은 API
- VM: bochs GPU가 1280x800을 최우선 모드로 알려줌 → `PERENNIS_OUTPUT_MODE` 필요
- VM에 GPU 없음 → 컴포지터는 GLES2 렌더러, 셸은 `QT_QUICK_BACKEND=software`
- VM에 **한글 폰트 없음** → 셸 텍스트는 전부 영어
- VM 아이콘 테마: `adwaita-icon-theme` 51은 symbolic만 넣어 앱 아이콘이 없다.
  실제 full-color 앱 아이콘은 `hicolor`에 앱이 직접 넣은 `foot`·`firefox`뿐.
  KDE 앱 아이콘은 `breeze-icons`에 있어 `QIcon::setFallbackThemeName("breeze")`로 본다

## 아키텍처 메모

### 씬 트리

```
toplevel_tree
 └── scene_tree          ← 래퍼. node.data = perennis_toplevel
      ├── titlebar (rect + 버튼 3개, y=0)
      └── surface_tree   ← wlr_scene_xdg_surface_create() 결과 (y=TITLEBAR_H)
```

- `toplevel_window_box()` = 사용자가 보는 창 전체(타이틀바 포함) — 히트테스트 기준
- `xdg_toplevel->base->data` 는 `surface_tree` (popup 좌표의 기준)
- `toplevel_from_xdg()` = `surface_tree->node.parent->node.data`

### 창 목록 (컴포지터 ↔ 셸)

wlroots 0.20이 `zwlr_foreign_toplevel_management_v1` **서버 쪽을 통째로 제공**한다.
컴포지터는 상태를 핸들에 실어보내기만 하고, 셸은 **자체 Wayland 연결**로 직접
바인딩한다(Qt Wayland 내부 API를 건드리지 않기 위해).

QML은 **프로퍼티 읽기만** 의존성으로 잡고 함수 호출은 잡지 못한다. 그래서
`hasWindow(appId)` 함수 대신 `runningApps` 프로퍼티를 내보내고, 각 아이콘이
거기서 자기 appId를 찾는다 — 그래야 밑줄 바인딩이 다시 평가된다.

## M7 — 부팅 로딩화면 · 앱 창 모서리 · 윈도우 컨트롤 버튼 ✅ (완료)

| 단계 | 결과 | 커밋 |
|---|---|---|
| 1 컴포지터 로딩화면 | ✅ | `ed2eabc`~`50c443d` |
| 2 SceneFX 이관 | ✅ | `b4d0860` |
| 3 앱 창 모서리 둥글게 | ✅ | `65bab95`~`be1b0fe` |
| 4 윈도우 컨트롤 버튼 원형 | ✅ | `3a7d84d`, `bcfef54` |
| 5 문서 마감 | ✅ | 이 커밋 |

VM 실측으로 **파이어폭스 네 모서리가 둥글게** 나오는 것을 확인하고 닫았다. 3단계는
원인 추적이 길었다 — 덤프로 창 씬 트리를 찍어 "루트 표면 위를 각진 서브서피스가
같은 높이까지 덮고 있었다"를 확인하고 고쳤다. 픽스 과정과 함정은
[docs/milestones.md](docs/milestones.md)의 M7 절에 있다.

범위에서 뺀 것 (사용자 지시): GTK/WhiteSur 테마는 별도 작업. Plymouth/systemd
부팅 스플래시도 별도. 비활성 창 버튼 회색 처리도 넘어간다.

**M7에서 넘긴 것:** 최대화 창을 타이틀바로 드래그할 때 줌이 안 풀리는 문제 —
아래 "열려 있는 항목" 참고.

## 세부 기록 (여기서 안 읽는다)

이 문서는 **현재 상태와 다음 할 일**만 담는다. 세부 기록은 `docs/`로 옮겼다 —
세션이 매번 읽을 필요가 없기 때문이다. 필요할 때만 펼친다:

| 문서 | 무엇이 있나 | 언제 읽나 |
|---|---|---|
| [docs/milestones.md](docs/milestones.md) | M1~M7 상세 진행 기록 | 옛 결정의 배경을 확인할 때 |
| [docs/pitfalls.md](docs/pitfalls.md) | 겪은 함정 21개 (번호 유지) | 같은 지뢰를 밟기 전에 |
| [docs/debugging-log.md](docs/debugging-log.md) | 원인 추적·재현 절차 | 비슷한 증상을 다시 만났을 때 |
| [docs/coding-rules.md](docs/coding-rules.md) | 새 코드 작성 규칙·반복 실수 패턴 | **세션 시작 시 (1절 필수)** |
| [docs/known-tech-debt.md](docs/known-tech-debt.md) | 고치지 않고 남긴 결함 기록 | 다음 리팩터링 작업에서 |

**규칙:** 새 마일스톤이 끝나면 그 상세 기록은 `docs/milestones.md`로 내리고, 여기에는
한 줄 요약과 커밋 해시만 남긴다. 함정을 새로 만나면 `docs/pitfalls.md`에 번호를 이어 붙인다.

## 열려 있는 항목

- Dock 위에서 마우스를 휘두를 때 그래픽 지지직 — **VNC(SPICE) 아티팩트로 확인**
  (닫음 2026-11-02: 사용자가 VNC 성능 문제라고 확인. Perennis 렌더 문제가 아니다)
- `push-logs.sh`가 꺼져 있는 `arch@100.118.148.101`을 가리킴 — 재지정 필요
  (닫음 2026-10-31: 개발 기계는 우분투 상자다. `ubuntu@ubuntu.tail622efe.ts.net`으로
  바꿨고, VM에서 두 주소 모두 접속되는 것을 확인했다 — 함정 #14)
- 상단바 메뉴는 자리표시 상태 — M5에서 실제 동작 붙임
  (닫음 2026-10-31: 앞에 있는 창의 실제 메뉴가 뜨고 항목 클릭이 앱에 전달된다.
  함정 #13·#15·#16 참고)
- `run.sh`가 pull 실패를 삼킨다 — 함정 #11, `exit 1`로 고칠 것
  (닫음 2026-10-31: 단계마다 실패하면 멈추고 이유를 화면에 남긴다. pipefail로
  바꿔 빌드 출력도 화면에 흘린다)
- Dock 아이콘 호버 라벨의 색·크기는 실측이 아니다 — 레퍼런스에 라벨이 찍혀 있지 않다
  (닫음 2026-11-05: 사용자 지시 — 호버·라벨은 여기서 그만. 더 손대지 않고 지금 상태로 둔다)
- `Alt+F9`/`Alt+F10`/`Alt+F2` 동작 — **아직 화면 확인 전** (키보드는 사용자만 볼 수
  있다. 마우스·화면은 2026-10-27에 캡처로 다 확인했다)
  (닫음 2026-11-02: 사용자 확인 — 최소화·최대화·창 순환 **모두 정상 동작**)
- 최대화 창과 독 사이 9px 틈 — Mojave는 틈이 없다. 위 "최대화 창 배치" 참고
  (닫음 2026-11-02: 사용자 확인 — 틈이 메워졌다)
- **최대화된 창을 타이틀바로 끌면 줌이 안 풀린다** (2026-11-10, M7에서 넘김).
  macOS는 이때 줌을 풀고 **이전 크기로 되돌린 뒤** 그 창을 들고 움직인다. 지금은
  `process_cursor_move()`가 위치만 바꾸고 `maximized`를 안 풀어서 1920x956짜리
  창이 통째로 따라온다. 같은 뿌리로 **최대화 중 리사이즈해도 곡률이 안 돌아온다** —
  `process_cursor_resize()`도 `maximized`를 안 풀어 작아진 창이 `radius=0`으로
  굳는다. 원인은 확정, 코드는 미수정. 고칠 방향은 사용자가 정했다: **줌을 풀고
  이전 크기(`toplevel->saved`에 저장돼 있다)로 되돌린 뒤, 잡은 지점을 그 크기에
  맞춰 다시 앵커링**한다 (move·resize 양쪽).
  (닫음 2026-11-11: `dbd9de7` — `begin_interactive`에서 잡는 순간 복원. 사용자 확인 —
  드래그 시 이전 크기로 돌아간 뒤 따라오고, 리사이즈도 곡률이 유지된다)

