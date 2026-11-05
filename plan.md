# Perennis 구현 계획 · 상세

사용자용 요약은 [README.md](README.md). 이 문서는 설계 결정, 구현 상세, 검증
방법, 앞으로 할 일을 담는다.

**최종 갱신: 2026-10-22**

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

## 마일스톤 진행 상황

### M1 — 기본 컴포지터 ✅
tinywl 0.20.2 포크. `compositor/src/perennis.c`.

### M2 — layer-shell ✅
`wlr_layer_shell_v1_create(display, 4)`.

### M3 — Qt/QML 셸 ✅
- Dock: 호버·클릭 실행, 테마 아이콘, 창 있는 앱은 밑줄
- 상단바: 메뉴·시계 자리표시, `exclusive_zone`으로 창이 안 가림
- 셸 진입점은 `main.cpp` 하나 — `qputenv`로 layer-shell 통합을 켜야 한다
  (layer-shell-qt QML 모듈은 너무 늦게 호출해서 실패)

### M4 — 창 관리

| 항목 | 상태 | 커밋 |
|---|---|---|
| 최대화 | ✅ | `eacb9f8` |
| 최소화 | ✅ | `91a173f`, `be7fb56` |
| 창 장식 (xdg-decoration SSD) | ✅ | `dc5a123`, `b741aa3`, `6f72ae7` |
| 창 목록 (foreign-toplevel) | ✅ | |
| 최대화 폭 버그 (exclusive zone) | ✅ | `dfc7563` |
| 독 밑줄 + 최소화 창 우선 복원 | ✅ | `16102bf`, `98612db` |
| 종료 크래시 (리스너 누락) | ✅ | `f158d7d` |
| 런처 layer-shell 누출 | ✅ | `55804e3` |
| 애니메이션 | ✅ | `39d866f` |
| HiDPI / fractional | ✅ | `5092ede` |
| 멀티모니터 | ✅ | `a8e47d9` |

**남은 작업:** M4 항목은 코드까지 끝났다. 아래 셋은 아직 **VM 화면 확인 전**이다
(애니메이션은 슬라이드가 눈에 보이는지, HiDPI는 `wayland-info`에 두 global이
뜨는지, 멀티모니터는 VM에 출력이 하나뿐이라 코드 리뷰로만 확인).

- **애니메이션** — 서버 레벨 타이머 1개(`wl_event_loop_add_timer` +
  `wl_event_source_timer_update(…, 16)`). 창 map 시 24px 아래에서 올라오기,
  최소화/복원 슬라이드, 최대화 토글 위치 보간(~150ms ease-out).
  **해결된 불확실성:** 타이머 콜백의 노드 변경만으로 프레임이 갱신된다 —
  `output_frame`(perennis.c:922)이 매 프레임 `wlr_scene_output_commit()`을
  부르므로 명시 호출이 필요 없다
- **HiDPI** — `wlr_viewporter_create()` + `wlr_fractional_scale_manager_v1_create()`.
  실제 배율 지정은 하지 않는다(출력이 저해상도라 scale=1이 정답)
- **멀티모니터** — "첫 output" 하드코딩을 **커서가 있는 output** 기준으로 교체
  (`cursor_output()`, `toplevel_output()` 재사용). VM에 output이 1개뿐이라
  **코드 리뷰로만 검증**

### M5 — macOS풍 디자인 ✅ (완료)

레퍼런스는 **Mojave** (사용자가 Mac VM을 깔고 HiDPI를 끈 상태로 스크린샷 제공,
`refs/mojave/screenshots`). 값은 추측이 아니라 그 스크린샷의 픽셀 실측이다.
적용한 값은 전부 `shell/Theme.qml` 한 파일에 모여 있다.

**1차 — 정적 외형**

| 항목 | 전 | 후 (실측) | 커밋 |
|---|---|---|---|
| 메뉴바 높이 | 28 | **22** | `4f87866` |
| 메뉴바 배경 / 글자 | `#cc1c1c1e` / `#d0d0d5` | **`#252525` / `#ffffff`** | `4f87866` |
| 메뉴바 여백 / 간격 | 14 / 18 | **21 / 20** | `4f87866` |
| 메뉴바 아래 구분선 | 있음 | **없음** | `4f87866` |
| 독 배경 / 테두리 | `#cc1c1c1e` / 사방 1px | **`#0f0f0f` / `#b6b6b6` 1px, 위·좌우·모서리가 이어진 테두리** | `4f87866`, `77d8ffb` |
| 독 반경 / 바닥 여백 | 18 사방 / 8 | **6 위만 / 0** | `4f87866` |
| 아이콘 / 간격 | 32 (48 타일) / 10 | **56 (타일 없음) / 12** | `4f87866` |
| 실행 표시 | 흰 막대 16x3 | **4px 점 `#8b8b8b`** | `4f87866` |
| 컴포지터 타이틀바 | 28 | **22** (메뉴바와 정렬) | `bbd49b4` |
| 호버 라벨 | 없음 | **독 위 8px 앱 이름 풍선** | `f24d1d0` |
| 배경화면 | 없음 (검정) | **Mojave 배경 layer surface** | `a1a3d1e` |
| 메뉴 드롭다운 | 없음 | **실측값으로 렌더** (항목 19px, 왼쪽 22, 구분선 전체 폭 2px …) | `d7fce39` |

**검증:** 캡처 PNG 픽셀 실측으로 확인 (메뉴바 22px, 독 `x 818..1101 / y 1000..1079`,
위 모서리만 둥금, 점 4px가 바닥에서 3px, 라벨이 독 위 8px, 컴포지터 타이틀바
`y 22..43` + 트래픽 라이트 왼쪽 3개가 각 12x12 — kate 최대화 캡처 2026-10-27).

**최대화 창 배치 (실측):** 위 y=22(메뉴바 바로 아래), 좌우 `x 0..1919` 꽉 참,
아래 y=991 → 독(y=1000)과 **9px 틈**. `MAXIMIZED_BOTTOM_GAP`(8)의 의도된 값이지만
**Mojave는 메뉴바를 뺀 화면을 꽉 채우므로 9px 틈이 Mojave와 다르다.** 지금은 그대로 둔다.

**2차 — 동적 메뉴바 (앞에 있는 창의 실제 메뉴) ✅**

Wayland에는 "활성 창의 메뉴가 어디 있는가"를 알려주는 표준이 없다. KWin이 쓰는
`org_kde_kwin_appmenu`를 컴포지터가 중개하고, 셸이 D-Bus(`com.canonical.dbusmenu`)로
읽어 상단바에 그린다. 앱별 하드코딩이 아니라 **지원하는 앱이 자동으로 붙는** 경로다.

| # | 내용 | 커밋 |
|---|---|---|
| 1 | appmenu 프로토콜 벤더링 + 광고 | `c9aaa0f` |
| 2 | `create`/`set_address` 수신 + toplevel 역참조 | `bb772dd`, `dd5dd95` |
| 3 | 자체 프로토콜(`perennis_appmenu_v1`)로 셸에 주소 전달 | `c7197e5`, `26733c8`, `a404d4c` |
| 4 | 셸이 `GetLayout` 읽기 | `4217d22`, `3919258` |
| 5 | TopBar 드롭다운 렌더 + 항목 클릭 전달 | `44f35ca`, `4127ed0`, `bdbca1e` |

**검증 (kate, 2026-10-31):** `wayland-info`에 두 프로토콜이 뜨고, kate가
`set_address :1.x /MenuBar/2`를 보내면 셸이 `메뉴 11개`를 읽는다. 항목 클릭이
앱에 도달해 실제로 동작하는 것까지 사용자 화면으로 확인했다.
**Firefox도 같은 경로로 붙는 것을 사용자가 확인했다** (2026-10-31) — Qt 경로(kate)와
libdbusmenu 경로(Firefox)가 둘 다 통과했다.
함정 #13·#15·#16·#17·#18이 전부 이 작업에서 나왔다.

**3차 — 데스크톱(파인더) 메뉴 ✅**

창이 하나도 없거나 foot처럼 메뉴를 내놓지 않는 앱이 앞에 있으면 컴포지터가 빈
주소를 보내고 메뉴바가 통째로 비었다. macOS는 그 자리에 **파인더의 메뉴**가 있다 —
파인더가 그 자체로 앱이라 자기 메뉴를 내놓기 때문이다. 우리는 그 자리에 앱이
없으므로 **셸이 자기 메뉴를 대신 든다** (셸이 D-Bus로 자기 주소를 만들어 물려받는
방법도 있지만 자기 자신에게 왕복시킬 뿐이라 얻는 것이 없다).

| # | 내용 | 커밋 |
|---|---|---|
| 1 | 앱 목록을 `Apps.qml` 한 곳으로 모은다 (독의 `ListModel` 제거) | `ad7a120` |
| 2 | TopBar가 `appMenu.service`가 비면 자기 메뉴를 든다 + 항목 클릭 분기 | `ad7a120` |

`File` = 독이 띄우는 앱을 새 창으로 (`launcher.launch`), `Window` = 지금 창이 있는
앱들 (`windows.activateApp`). 항목을 실행하는 곳이 한 곳뿐이라(`activate`) 앱이
내놓은 메뉴는 D-Bus로, 셸의 메뉴는 그 자리에서 처리한다.

**4차 — 애플로고 자리 + 바탕화면 포커스 ✅**

바탕화면을 눌러도 **컴포지터가 포커스를 놓지 않아서** 3차의 데스크톱 메뉴가 뜰 일이
없었다 (창이 하나도 없을 때만 떴다). 배경 layer surface나 아무것도 없는 자리를
누르면 포커스를 놓는다 — 띠·독을 눌렀을 때는 놓지 않는다 (macOS도 메뉴바를 눌러도
앞 앱은 그대로다). `focus_toplevel()`은 NULL에 no-op이고 그 계약에 최소화 경로가
기대고 있어서 따로 만들었다.

상단바 맨 왼쪽 "Perennis"는 macOS의  메뉴 자리다 (사용자가 짚어줌). 아이콘은 나중에
받기로 하고 지금은 이름을 쓴다.

| # | 내용 | 커밋 |
|---|---|---|
| 1 | 바탕화면 클릭 → 포커스 해제 (+ 셸에 빈 주소 전달) | `8a3da66` |
| 2 | 비활성 항목 클릭이 메뉴를 닫던 것 수정 | `035d1ab` |
| 3 | 애플로고 자리 메뉴 + `About.qml` 오버레이 | `035d1ab` |

비활성 항목 버그의 원인: 항목 `MouseArea`를 `enabled: false`로 껐더니 클릭이 아래
깔린 닫기용 `MouseArea`로 내려가 메뉴가 닫혔다. 이제 항목·구분선이 클릭을 삼키고
비활성·구분선이면 아무 일도 하지 않는다 (macOS와 같다).

항목: `Perennis 정보` / `잠자기` / `재시작…` / `시스템 종료…` / `로그아웃`.
재시작·종료는 polkit 정책이 `allow_active=yes`라 암호 없이 동작한다 (VM 확인:
`/usr/share/polkit-1/actions/org.freedesktop.login1.policy`). **로그아웃만 `pkill -x
perennis`다** — 셸이 컴포지터를 끝낼 통로가 없다 (컴포지터를 끝내는 건 지금
Alt+Escape뿐). 제대로 하려면 셸→컴포지터 요청 인터페이스가 필요하고, 그건 세션
관리라는 별개 작업이다.

**5차 — 창을 닫으면 메뉴가 남던 것 ✅**

| # | 내용 | 커밋 |
|---|---|---|
| 1 | 닫힘·마지막 창 최소화에도 셸에 알린다 | `5bf9535` |

사용자 실측: "파이어폭스를 실행하고 바탕화면 한번 클릭했다 혹은 클릭안해도 파이어폭스에
x버튼을 눌러서 끄면 파이어폭스 메뉴가 그대로 남아있어. 그상태에서는 바탕화면을 클릭해도
메뉴가 안바뀌고."

원인이 둘이 겹쳐 있었다. 하나는 **`xdg_toplevel_unmap`이 `appmenu_notify_active()`를
부르지 않는 것** — 셸은 닫힌 창의 `service`/`path`를 계속 들고 있었다. 다른 하나는
그 다음에 바탕화면을 눌러도 **`unfocus_toplevel()`이 조기 반환**하는 것 — 표면이
사라지면 wlroots가 키보드 포커스를 먼저 비우므로 `prev_surface == NULL`이 되고,
알림까지 같이 건너뛰었다. 그래서 한 번 어긋나면 스스로 복구할 길이 없었다.

이제 놓는 일은 `unfocus_toplevel()` 한 곳에서만 한다: 비활성 표시 + 키보드 포커스
비우기 + **셸에 알리기(무조건)**. 부르는 곳은 셋 — 바탕화면 클릭, 창 닫힘, 마지막 창
최소화. 손으로 적으면 세 번째를 빠뜨린다 (닫힐 때가 그랬다).

`unmap`에서는 `focused_toplevel()` 비교만으로 부족하다: **포커스가 이미 비어 있는
것도 놓아야 할 신호**로 본다. 포커스가 다른 창에 있으면 부르지 않는다 — 그 창까지
놓아 버린다 (함정 #20).

**메뉴 픽스처 (`tools/menufixture`, `935d006`)** — kate·Firefox의 메뉴로는 비활성
항목·숨김 항목·아주 긴 라벨·화면보다 긴 메뉴·밑줄 니모닉·런타임 변경(`LayoutUpdated`)을
만들 수 없다. `QMenuBar`로 그 경우를 전부 만들어 두고 **누른 항목을
`/tmp/menufixture.log`에 남긴다** — 클릭이 앱에 도달했는지는 "앱이 반응했다"보다
로그 한 줄이 훨씬 분명하다 (Event 인자 타입이 틀려 클릭이 조용히 죽었을 때
kate가 아무 반응이 없다는 것 말고는 알 길이 없었다 — 함정 #18).
**`run.sh`는 이것을 빌드하지 않는다** — `make -C tools/menufixture`를 따로 돌려야 한다.
**실행하려면 환경 변수를 `export`해야 한다** — 컴포지터는 자기 자식에게만
`WAYLAND_DISPLAY`를 물려주므로 tty·SSH의 셸에서는 직접 줘야 하고, `A=b C=d`처럼
값만 적은 줄은 자식에게 안 물려진다 (실측: 두 번 헛걸음했다).

**픽스처 1차 검증 (2026-11-01, 사용자)** — 11개 항목 중 9개 정상. 걸린 것 둘:

| 증상 | 원인 | 커밋 |
|---|---|---|
| `Checkable`에 체크 표시가 안 뜬다 | `readMenuItem`이 `toggle-type`/`toggle-state`를 안 읽었다 | `a103cc6` |
| 체크 표시가 포커스를 옮겼다 와야 나타난다 | 메뉴를 열 때 다시 읽지 않았다 (함정 #21) | `3ed667c` |
| View 30개가 22개쯤에서 어설프게 잘린다 | `dropdownHeight`의 `min()`이 항목 중간을 잘랐다 | `718fde1` |

`Add Item`을 누르면 메뉴가 닫히고 다시 열면 항목이 있는 것은 **정상**이다 —
항목을 누르면 메뉴가 닫히는 게 macOS 동작이고(`activate()`가 그렇게 한다),
`LayoutUpdated` 경로도 살아 있다 (다시 열었을 때 늘어나 있었다).

**M5 남은 것은 환경 제약뿐이다 (미완이 아니다).** 2026-11-04 기준:

- **독 유리 재질** — VM의 llvmpipe가 GLES2를 돌리지만 Qt 셸이
  `QT_QUICK_BACKEND=software`로 그려 `ShaderEffect`·`MultiEffect`가 무시된다.
  실기(또는 `opengl` 백엔드가 동작하는 환경)에서만 확인 가능. 레퍼런스 자체가
  불투명하므로(#0f0f0f) 대조할 값도 없다
- **파이어폭스 창 버튼** — GTK가 직접 그리므로 프로토콜상 컴포지터가 바꿀 수 없다
  (함정 #6). GTK 테마·설정 제공은 별개 작업(M7의 GTK 설정 통합)에서 다룬다
- ~~**파이어폭스 메뉴**~~ — 2026-10-31 사용자 확인 완료
- **긴 메뉴 스크롤·서브메뉴** — 1단계 의도적 범위 밖. 별개 작업으로 분리됨
- ~~**상단바 앱 이름 자리**~~ — M6 6a에서 완료 (`5db5368`·`da2be37`·`9bc9b92`)
- ~~**애플 자리 아이콘**~~ — U+2726(✦) 글자로 대체 (`64d3ddf`). 사용자가 실제
  아이콘을 주면 `TopBar.qml`의 Text가 Image로 바뀐다 (자리는 이미 있다)
- ~~**메뉴 바로가기 열(⌘N)**~~ — M6 6c에서 완료 (`c00bec5`)
- ~~**아이콘 그림자·반사**~~ — 실측 결과 없음. 테두리 바깥 1px 선만 그렸다 (`b3cecaa`)
- ~~**독 여백 미세 조정**~~ — `b3cecaa`에서 1px 어긋남 두 곳 수정
- **폰트** — 닫힘. 사용자: *"폰트는 pretendard 그거 제일 비슷한거 준거야"*
  (2026-11-04). `Theme.qml`의 `font.family`가 최종값이다

### M6 — 셸이 컴포지터를 제어한다 ✅ (완료)

셸이 컴포지터를 **보기만** 하던 단계에서 끝났다. 세션을 끝내고, 창을 닫고, 최소화하는
**명령을 보내는 통로**를 열고 그 위에 상단바 앱 관리 UI를 세웠다. 2026-11-04 완료.

| # | 내용 | 커밋 | 검증 |
|---|---|---|---|
| 1 | 세션 프로토콜(`perennis_session_v1`) 벤더링 + 광고 | `34658f9` | VM 확인 |
| 2 | `logout` 구현 — 모든 창에 close → 다 닫히면 종료, 5초 타임아웃 | `b1a3688` | VM 확인 |
| 3 | 셸 `Session` 클래스 + 애플 메뉴 `Log Out…` 배선 (`pkill` 제거) | `119f15c` | VM 확인 |
| 4 | 컴포지터가 foreign-toplevel 최소화·최대화 **요청**을 청취 | `25b84ad` | 6b의 Hide로 검증 |
| 5 | `WindowList` 확장 (`activated`·`activeApp`·`minimizedExists` + invokable 4개) | `efada39` | VM 확인 (`/tmp/dock.log`) |
| 6a | 상단바 앱 이름 자리 (앱 없으면 `Finder`) | `5db5368` `da2be37` `9bc9b92` | VM "ok" |
| 6b | 그 자리에 합성 메뉴(Hide/Hide Others/Show All/Quit) + 동작 | `8eb6cf3` | VM "Hide Editor가 kate를 내렸다" |
| 6c | 바로가기 열(⌘H·⌥⌘H·⌘Q) 오른쪽 정렬 | `c00bec5` | VM "잘 나오네" |
| 7 | `plan.md` 반영 (이 절) | — | — |

**1~3단계 검증 근거:** Log Out을 누르면 창들이 닫히고 세션이 끝나며, 셸이 좀비로
남지 않는다. Qt의 Wayland 플러그인이 "The Wayland connection broke"로 즉시 abort하는
현상은 계획서가 "남을 때만 고친다"고 열어 둔 항목이었고, 이걸로 닫혔다.

**4단계 검증 근거:** 6b의 `Hide Editor`가 실제로 kate 창을 내렸다 — 셸 →
`foreign set_minimized` → 이 리스너 → `toplevel_set_minimized`가 전부 이어졌다.
`Alt+F9`/`Alt+F10`은 이 리스너를 지나지 않으므로(직접 호출) 이게 유일한 확인 경로였다.

**M6에서 확인된 사실 (함정):**

- **foreign-toplevel의 `set_minimized`/`set_maximized`(컴포지터→셸 통지)는 요청 신호를
  발생시키지 않는다.** 클라이언트의 **프로토콜 요청**만 `request_minimize`/
  `request_maximize`를 발생시킨다 (해제도 같은 신호에 `bool = false`).
- **v1 프로토콜에는 상태 인자가 없다.** `set_minimized(handle, state)`는 v2+이고
  우리는 v1을 바인딩한다 — 숨기기는 `set_minimized(handle)`, 되살리기는
  `unset_minimized(handle)`로 나눠 부른다.
- **QML은 함수 호출을 의존성으로 잡지 못한다** — `activeApp`·`minimizedExists`는
  반드시 프로퍼티여야 한다 (함정 #8).
- **`refresh()`의 조기 반환을 세 값 비교로 넓혀야 했다.** `if (apps == m_runningApps)
  return;`을 그대로 두면 활성 창만 바뀌었을 때 앱 이름이 안 바뀐다.
- **map 전의 창을 활성화하면 죽는다** (`bd41d11`). 핸들은 창 **생성** 시, 목록은
  **map** 시 들어간다 — `focus_toplevel`은 `mapped`일 때만 부른다.

**6a 실측 보정 (레퍼런스 하이라이트 상자 두 장으로 확정):**

```
                 하이라이트 상자     글자(글리프)     좌/우 여백
사과 자리         x=10..44  (35)    x=21..33 (13)    11 / 11
"Finder" 자리     x=45..106 (62)    x=55..97 (43)    10 /  9
"File" 자리       (안 찍힘)         x=117..137 (21)
```

- `da2be37`: 사과·이름 사이가 40px였다. 두 상자는 **맞붙어 있다** —
  `barSpacing`(20) spacer 두 개를 뺐다
- `9bc9b92`: 첫 상자의 왼쪽 끝은 x=10. `Theme.qml`의 `barPadding`(21)은 **글리프**
  끝인데 우리는 Row의 `leftMargin`(상자 끝)에 그대로 써서 글리프가 31에 섰다 →
  `barPadding - menuTitlePad`로 당겼다. 제목들이 전부 10px 왼쪽으로 온다
- 6b에서 앱 이름을 `menus`의 index 0으로 옮기면서 6a의 별도 Item은 지웠다
  (그대로 두면 제목이 두 번 그려진다)

**6c 실측 (`more-detail-on-top-bar.png`, 드롭다운 안):**

```
                 라벨 잉크        바로가기 잉크     패널 안쪽
"Hide Finder" ⌘H   x=67..139      x=192..214      x=223
"Hide Others" ⌥⌘H  x=67..142      x=177..214      x=223
"Show All"         x=67..?        없음
```

- 바로가기는 **오른쪽 정렬**이다 (두 줄의 잉크 오른쪽 끝이 같은 214).
  이름↔바로가기 간격은 상수가 아니다 — 실측 53·35로 줄마다 다르다.
  그래서 `menuShortcutGap`(10)은 이름이 길 때 닿지 않게 하는 **하한**이고,
  레퍼런스의 두 줄은 어차피 걸리지 않는다
- `⌘`·`⌥`는 **Pretendard에 글리프가 없다.** Qt가 폰트를 넘겨 그린다
  (VM에 있는 것: ⌘·⇧는 Noto Sans CJK, ⌥는 DejaVu Sans). 네모(□)로
  나오지 않는 것은 `tools/qmlrender`로 렌더해 확인했다 — 라벨과 획 굵기가
  미묘하게 다른 것은 이 때문이다

## 겪은 함정 (다시 빠지지 않게)

### 1. `wlr_scene_rect`에는 opacity가 없다
버퍼 노드에만 있다. 그래서 페이드 애니메이션은 타이틀바가 빠져 어색해진다.

### 2. wlroots 매니저 리스너는 반드시 제거한다
`main()`이 `new_decoration`·`new_layer_surface`를 `wl_signal_add`하고
`wl_list_remove`를 빠뜨려서 **매 종료마다 SIGABRT**였다. wlroots가 자기 매니저를
파괴할 때 리스너 목록이 비어 있기를 assert한다:

```
types/wlr_xdg_decoration_v1.c:265: handle_display_destroy:
Assertion `wl_list_empty(&manager->events.new_toplevel_decoration.listener_list)' failed.
```

크래시 전에 화면 정리가 중단되므로 "멈춘 화면"이 남는다.
**새 매니저에 리스너를 달면 `main()` 끝 제거 묶음에 반드시 넣는다.**

### 3. `QProcess::startDetached(program, args)`는 정적 오버로드를 고른다
정적 버전은 내부에 임시 `QProcess`를 만들어 쓰므로 `setProcessEnvironment()`가
**무시된다**. 코드는 반영되고 빌드도 되는데 효과가 없다 — "코드가 반영 안 된
것 같다"로 나타난다. 반드시 `setProgram`/`setArguments` + 비정적
`startDetached(nullptr)`(qprocess.h:136)를 쓴다.

### 4. 셸의 layer-shell 통합이 런처가 띄운 앱에 상속된다
`QT_WAYLAND_SHELL_INTEGRATION=layer-shell`은 셸 자신의 창을 위한 것이다. 런처가
띄운 Qt 앱(kate)이 이걸 물려받으면 xdg-toplevel이 아니라 **layer surface**로
뜬다 → 장식 없음(3버튼 없음), 앵커 없어 화면을 꽉 채움, 메뉴 실패
(`Cannot attach popup of unknown type`). 자식 환경에서 이 변수를 지운다.

### 5. wlroots는 layer-shell exclusive zone에서 **한쪽 edge만** 예약한다
`Top` 단독 또는 `Top|Left|Right` → TOP, `Bottom`/`Left|Right|Bottom` → BOTTOM,
`Left` → LEFT, `Right` → RIGHT, 네 개 전부 → NONE. 이걸 잘못 다뤄 최대화 창이
화면 폭을 못 채우는 버그가 있었다(`dfc7563`).

### 6. 파이어폭스는 xdg-decoration 객체를 아예 만들지 않는다
VM 로그에 0건 (실측). 따라서 컴포지터 정책으로 장식을 붙일 수 없다. 대신
VM 파이어폭스 프로필 `user.js`에 `browser.tabs.inTitlebar=0`
(GTK 기본값이 `appmenu:close`라 X 버튼만 나온다).

### 9. `button-layout`은 콜론 **뒤**가 오른쪽이다 (macOS와 반대)
`gsettings … button-layout` 문자열은 **콜론 앞이 창의 왼쪽 모서리, 뒤가 오른쪽**이다
(스키마 설명 실측: "the colon separates the left corner of the window from the right
corner"). 그래서 macOS처럼 버튼을 왼쪽에 놓으려면 콜론이 **뒤로** 가야 한다:

```
gsettings set org.gnome.desktop.wm.preferences button-layout "minimize,maximize,close:"
```

2026-10-25까지 `':minimize,maximize,close'`로 적혀 있었고, 그래서 파이어폭스 버튼이
**오른쪽**에 있었다. 순서만 바꾼다 — 버튼이 나오게 하는 것과 위치는 별개다.

⚠️ **버튼이 왼쪽으로 가도 macOS처럼 되지는 않는다.** Mojave의 트래픽 라이트는
**색 원**인데 GTK `Default` 테마는 회색 기호를 그린다. 색 원은 GTK 테마가 정하는
것이라 macOS풍 테마(WhiteSur 등)가 필요하다. VM에는 `Default`/`Emacs`뿐이다.

### 10. 씬 트리 형제는 만든 순서대로 그려진다
`toplevel_tree`를 먼저, `layer_tree`를 나중에 만들어서 **모든 layer surface가 창보다
위**에 있었다. 배경 layer surface(불투명·전체 화면)를 넣자 창이 통째로 사라졌다 —
창은 정상이었고 배경이 덮은 것이었다. 레이어마다 트리를 나눠야 한다:

```
background → toplevel → bottom → top → overlay  (만든 순서 = 그리는 순서)
```

`current.layer`는 `new_surface`를 방출하기 **전에** 설정되므로 배경 surface를 만드는
순간 올바른 트리를 고를 수 있다. M2부터 있던 잠재 버그이기도 하다 — 트리가 하나뿐이라
네 레이어가 같은 트리 안에서 씬 순서로 섞여 있었다 (`f5ba310`).

### 7. `wl_list_insert`는 맨 앞에 넣는다
`focus_toplevel`이 창을 리스트 맨 앞으로 옮기므로 `toplevels.prev`가 가장
오래전에 포커스된 창이다 → `Alt+F2`가 LRU부터 순환한다.

### 8. QML은 프로퍼티 읽기만 의존성으로 잡는다
함수 호출은 잡지 못한다. 그래서 `runningApps` 같은 프로퍼티로 내보낸다.

## 디버깅 기록

- **최대화 폭 버그** — `MARK usable 1280x616+0+28` vs 수정 전 `1224x616+28+28`로
  수치 증명
- **독 밑줄** — headless에서 `qml: RUNNING [foot]` + `DOCK w=242 h=76 reserved=76`
- **아이콘** — headless에서 `ICON [foot] status=1 32x32` (로드 성공),
  `ICON [kate] status=3 0x0` (테마에 없어 Error → 글자 폴백)

### 11. `run.sh`는 pull에 실패해도 조용히 옛 코드를 빌드한다
`git -C "$ROOT" pull --ff-only || echo "pull 실패 — 로컬 코드로 계속"` — 그래서
pull이 거부돼도 빌드가 진행되고, **화면에는 아무 표시가 없다.** 2026-10-26에 이걸로
두 번 헛짚었다: 커밋이 반영된 줄 알고 캡처를 두 번 봤는데 둘 다 옛 바이너리였다.

pull이 가장 흔히 거부되는 이유는 **작업 트리의 untracked 파일이 merge에 덮일 때**다:

```
error: The following untracked working tree files would be overwritten by merge:
	shell/Background.qml
	shell/assets/mojave-wallpaper.jpg
```

(scp로 파일을 밀어 넣어 두면 이렇게 된다. 앞으로는 커밋 → VM에서 pull만 쓴다.)
확인은 pull 출력의 `d8a5196..f5ba310`이나 `git log --oneline -1`로 한다.

**고칠 것:** pull 실패 시 `exit 1`로 멈추게 바꾼다. 조용한 폴백은 "코드가 반영
안 된 것 같다"로 나타나 함정 #3과 증상이 같다.

### 12. 작업 트리에서 파일이 사라지면 화면이 검게 나온다
`shell/Background.qml`과 `shell/assets/`가 `git status`에 ` D`(삭제)로 남아
배경 layer surface를 만들 QML이 없어졌고, 화면이 검은색으로 돌아갔다. git은 여전히
추적 중이라 `git restore <경로>` 한 줄이면 복구된다. 증상이 "렌더가 깨졌다"처럼
보여도 **먼저 `git status`를 본다.**

### 13. KDE appmenu에는 **이벤트가 하나도 없다** — 그리고 registrar가 관문이다
`org_kde_kwin_appmenu`는 전부 클라이언트→컴포지터다(매니저는 `create`, 오브젝트는
`set_address`/`release`). 컴포지터는 주소를 **받아 저장**할 수는 있어도 그걸 셸에
밀어줄 길이 프로토콜에 없다 — 그래서 `perennis-appmenu-v1`을 따로 광고한다.
이벤트를 둘로 나누지 않고 `menu_changed(service, path)` 하나로 둔 이유는, 포커스가
없는 것과 주소를 아직 안 알린 것이 셸에게는 같은 일이라 선 위에서도 같아야 하기
때문이다.

더 중요한 것: **`com.canonical.AppMenu.Registrar`가 없으면 kate도 Firefox도
`create`를 한 번도 보내지 않는다.** Qt는 `QGenericUnixTheme::createPlatformMenuBar()`
에서 `isDBusGlobalMenuAvailable()`을, Firefox는 `DBusMenuBar::OnNameOwnerChanged()`에서
이름 소유자를 먼저 확인하고 없으면 즉시 돌아간다. 컴포지터가 프로토콜을 광고하는
것만으로는 부족하고, 셸이 그 이름을 점유해야 한다 (main.cpp의 `AppMenuRegistrar`).
이건 계획에 없던 전제였다 — 앱이 왜 조용한지 로그로는 안 보인다.

### 14. 개발 기계가 바뀌면 `push-logs.sh`의 주소도 바뀐다
하드코딩된 주소는 **조용히 죽는다.** 예전 메인컴(`arch@100.118.148.101`)이 사라진
뒤로 매 실행이 로그 전송에 실패했는데, 실패를 삼키고 있었고(`exit 0`) ConnectTimeout도
없어서 TCP 타임아웃까지 매달렸다 — 증상은 "run.sh가 무응답"으로 보였다.
지금은 `ubuntu@ubuntu.tail622efe.ts.net`(개발 기계)이고, VM에서 접속되는 것을
확인했다. **주소를 의심하기 전에 "왜 아무것도 안 뜨지"를 먼저 묻는다.**

### 15. wayland-client는 dispatch가 끝나도 flush하지 않는다
셸이 `bound perennis_appmenu_v1`을 찍었는데 컴포지터에는 bind 로그가 없었다.
`wl_registry_bind`는 요청을 **큐에 넣을 뿐**이고, flush는 다음
`wl_display_dispatch` 때 일어난다. 그 dispatch는 fd가 readable일 때만 도는데,
컴포지터가 그 프로토콜로 아무것도 안 보내면 그때가 오지 않는다 — 요청이 영원히
큐에 갇힌다. 생성자의 `wl_display_flush`는 `wl_display_get_registry` 요청만
보낸다(registry 콜백은 그 뒤에 불린다).

`WindowList`가 같은 패턴으로 멀쩡한 건 생성자에서 `wl_display_roundtrip`을 하기
때문이다 — roundtrip은 flush와 dispatch를 같이 한다. **`WindowList`를 베꼈다고
안전한 게 아니다.**

### 16. 창은 **포커스를 받을 때** `server->toplevels`에 들어간다
`wl_list_insert(&server->toplevels, ...)`는 `server_new_xdg_toplevel`이 아니라
`focus_toplevel`에 있다. 그래서 창이 만들어지는 시점에 `toplevel_for_surface()`로
창을 찾는 코드는 **항상 실패한다** (로그의 `windows=0`이 그 증거였다).
appmenu 짝짓기는 그래서 `focus_toplevel`에서 한다 — 거기가 리스트에 들어간 직후다.

### 17. `QDBusPendingReply<..., QDBusArgument>`는 컴파일되지 않는다
Qt는 리플라이 타입을 `arg >> item`으로 읽는데 `QDBusArgument`에는 그 연산자가
없다 (`qdbusargument.h:154`). 메시지에서 `QVariant`로 꺼내면 캐스트라서 문제가
없다: `watcher->reply().arguments().at(1).value<QDBusArgument>()`.

### 18. D-Bus 인자는 시그니처가 **정확히** 같아야 슬롯에 닿는다
`dbusmenu.Event(i id, s eventId, v data, u timestamp)`의 네 번째는 **variant**다.
`QVariant(0)`을 그대로 넘기면 int32('i')로 실려 나가고, Qt의 디스패치는
`Event(int,QString,int,uint)`에 맞는 슬롯을 못 찾는다. 호출은 앱에 **도착하므로**
보내는 쪽에는 아무 오류도 없고, 앱 로그에만 이게 남는다:

```
qt.dbus.integration: QDBusConnection: couldn't handle call to Event, no slot matched
qt.dbus.integration: Could not find slot QDBusMenuAdaptor::Event
```

증상은 "메뉴 항목을 눌러도 앱이 아무 반응이 없다"(kate의 File > Quit)였다.
`QVariant::fromValue(QDBusVariant(QVariant(0)))`으로 감싸 보낸다. `asyncCall`은
인자를 `QVariant(arg)`로 **직접 생성**하므로 QDBusVariant를 그냥 넘기면 그것부터
컴파일되지 않는다 (`qdbusabstractinterface.h:113`). Qt 어댑터의 실제 시그니처는
`/usr/include/qt6/QtGui/6.*/QtGui/private/qdbusmenuadaptor_p.h`에 있다.
로그가 셸 로그에 섞여 나오는 이유: 셸이 런처로 띄운 앱은 셸의 stdout/stderr를
물려받아 `startDetached`여도 **같은 파일로** 출력한다 — `/tmp/dock.log`의 줄이
전부 셸 것이 아니다.

### 19. 다른 Qt로 만든 빌드 잔재가 남아 있으면 로컬 빌드가 엉뚱한 곳에서 죽는다

개발 기계에 Qt6를 깔고 셸을 컴파일했더니 이 오류로 멈췄다:

```
main.moc:11:10: fatal error: QtCore/qtmochelpers.h: No such file or directory
```

`qtmochelpers.h`는 Qt 6.4의 `qt6-base-dev`에 **없다**. 원인은 헤더가 아니라
**`shell/main.moc`이 저장소에 남아 있던 것**이다 — 2026-10-12에 더 새 moc(6.12,
VM 쪽 Qt)로 만들어 둔 산출물이 `.gitignore`에 가려 눈에 안 띄었고, `#include
"main.moc"`은 **자기 디렉터리를 먼저** 보므로 내가 만든 moc 대신 그게 잡혔다.
`.o`·`perennis-shell`·프로토콜 스텁도 같이 남아 있었다.

`make`는 `.cpp`보다 `.moc`이 새로우면 다시 만들지 않으므로, 빌드 잔재를 다른
Qt/다른 기계에서 가져오면 계속 깨진다. 증상이 "헤더가 없다"로 나와서 헤더를
찾아 헤매게 된다 — **`make clean`이 먼저다.**

### 20. 표면이 사라지면 wlroots가 먼저 키보드 포커스를 비운다

`xdg_toplevel_unmap`에서 "이 창이 앞에 있었나?"를
`focused_toplevel(server) == toplevel`로만 물으면 **false가 나올 수 있다**.
unmap 시점에는 `seat->keyboard_state.focused_surface`가 이미 NULL일 수 있어서다.
그래서 닫힌 창이 앞에 있었는데도 셸에 알릴 기회를 놓쳤고, 파이어폭스 메뉴가
메뉴바에 남았다 (5차).

`focused_toplevel()`은 포커스가 layer surface에 있을 때도 NULL을 준다 —
"아무도 없다"와 "셸이 본다"를 구분하지 못한다. 포커스를 직접 보는 편이 낫다:

```c
if (seat->keyboard_state.focused_surface == NULL ||
		focused_toplevel(server) == toplevel) { ... }
```

그리고 창이 닫히는 자리에서는 **`wl_list_remove`보다 먼저** 불러야 한다 —
`toplevel_from_xdg()`가 그 목록을 뒤져 foreign 핸들을 찾는다.

### 21. dbusmenu에서 항목이 바뀌었다고 다 LayoutUpdated가 오지는 않는다

체크 항목을 눌러도 셸 화면에 체크 표시가 안 생겼다. 앱 안에서는 토글이 정상이라
(포커스를 옮겼다 돌아오면 표시가 생겼다) 남은 것은 **셸이 언제 다시 읽는가**였다.

셸은 주소가 바뀌거나(포커스 이동) `LayoutUpdated`가 왔을 때만 다시 읽었다.
그런데 com.canonical.dbusmenu에는 속성 변화만 알리는 `ItemsPropertiesUpdated`
(`a(ia{sv})` 두 개)가 따로 있다 — 체크 토글은 그쪽으로만 올 수 있고, 그러면 셸이
듣지 않으니 옛 목록을 계속 보여준다.

**확인한 것과 추측을 가른다:** "셸이 다시 읽지 않아서 화면이 낡았다"는 확인했다
(포커스를 옮기면 나타났다 = 다시 읽으면 최신이 나온다). **어느 신호를 Qt가
보내는지는 확인하지 못했다** — 개발 기계의 `offscreen` 플랫폼에서는 Qt가
dbusmenu를 아예 export하지 않아(`dbus-monitor`에 신호 0건) 관찰할 수 없다.
그래서 아래 해법은 신호 종류에 기대지 않는 쪽으로 골랐다.

고친 방법은 신호를 더 듣는 게 아니라 **메뉴를 열 때마다 `GetLayout`을 다시
부르는 것**이다 (`AppMenu::refresh()`, TopBar의 `toggleMenu`). 어떤 신호를 보내는
앱이든 결과가 같고, dbusmenu에서 원래 메뉴를 열 때 하도록 되어 있는 일이기도 하다
(그래서 `AboutToShow`라는 요청이 따로 있다). 신호를 하나씩 따라가는 방식은
앱마다 다른 것을 또 놓친다.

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
- Dock 아이콘 호버 라벨의 색·크기는 **실측이 아니다** — 레퍼런스 스크린샷에 라벨이
  찍혀 있지 않다(VM이 확대·라벨을 꺼둔 상태로 찍혔다). `Theme.qml`에 그렇게 적어 뒀다
  (2026-11-02: 사용자가 라벨이 나온 레퍼런스를 주기로 했다 — 받으면 실측으로 바꾼다)
- `Alt+F9`/`Alt+F10`/`Alt+F2` 동작 — **아직 화면 확인 전** (키보드는 사용자만 볼 수
  있다. 마우스·화면은 2026-10-27에 캡처로 다 확인했다)
  (닫음 2026-11-02: 사용자 확인 — 최소화·최대화·창 순환 **모두 정상 동작**)
- 최대화 창과 독 사이 9px 틈 — Mojave는 틈이 없다. 위 "최대화 창 배치" 참고
  (닫음 2026-11-02: 사용자 확인 — 틈이 메워졌다)

## 나중에 할 것 (권고, 사용자 요청 2026-10-22)

### Dock 아이콘의 창 상태를 더 확실히 구분한다

**사용자 요청:** "창이 떠있을 때와 최소화할 때 아이콘 구분을 좀 더 확실하게.
윈도우처럼 창을 보고 있으면 창이 떠있다고 알려주는 하이라이트 효과가, 창이
꺼지면 흰색 선만 남기고 사라지고 그렇게 하는 게 좋겠어." — 권고 사항이므로
**나중에** 수정한다. 지금은 하지 않는다.

**2026-11-02: 사용자가 macOS에서 레퍼런스를 직접 뽑아 주기로 했다.** 지금 표는
"원하는 모습"이지 실측이 아니다 — 사진을 받으면 macOS 실제 값(하이라이트 유무·
색·모양, 점/밑줄의 크기와 아이콘과의 거리)을 재서 이 표를 대체한다.

**원하는 모습** (Windows 작업표시줄 방식):

| 창 상태 | 아이콘 |
|---|---|
| 보이는 창이 있음 | 아이콘 뒤에 하이라이트(밝은 배경/테두리) **+ 흰 밑줄** |
| 최소화된 창만 있음 | 하이라이트 없음, **흰 밑줄만** |
| 창 없음 | 아무 표시 없음 |

**M6 5단계에서 재료가 일부 생겼다.** 셸이 이제 `activeApp`(지금 활성 창의 앱 id)과
`minimizedExists`(시스템에 최소화된 창이 하나라도 있는가)를 Q_PROPERTY로 내보낸다
(`efada39`). 그러나 이 둘만으로는 아래 표를 채울 수 없다 — `activeApp`은 **포커스된**
창의 앱만 알려 주고(앱 A가 보이지만 앱 B에 포커스가 있으면 A를 놓친다),
`minimizedExists`는 **시스템 전체**의 불리언이라 앱별 최소화 여부를 구분하지 못한다.
그래서 **앱별 "보이는 창이 있는가"** 를 내보내는 프로퍼티가 여전히 필요하다.

**구현 방법:**

1. `shell/main.cpp` — `refresh()`에서 보이는 창이 하나라도 있는 앱 id 목록을
   추가로 만든다 (예: `Q_PROPERTY(QStringList visibleApps …)` + `visibleAppsChanged`).
   `refresh()`의 조기 반환은 M6 5단계에서 이미 세 값(`apps`·`activeApp`·
   `minimizedExists`)을 비교하도록 넓혀져 있다 — 여기에 `visibleApps`를 네 번째로
   넣어야 한다. 한쪽만 바뀌는 경우가 있다
2. `shell/Dock.qml` — 아이콘 delegate에 `readonly property bool visibleWindow:
   windows.visibleApps.indexOf(icon.appId) >= 0`을 추가하고, 그걸로 하이라이트
   `Rectangle`(아이콘 뒤, 둥근 모서리)을 `opacity`/`color` 애니메이션과 함께 넣는다.
   밑줄은 지금처럼 `running`을 그대로 본다

**주의:** `runningApps`와 별개 프로퍼티로 두면 QML이 두 프로퍼티를 각각 의존성으로
잡으므로 바인딩이 제대로 다시 평가된다 (함수 호출은 잡지 못한다 — "겪은 함정 8").

