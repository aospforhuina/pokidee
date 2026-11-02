# 다음에 할 일 — 2026-11-02 기준

위에서부터 순서대로. **각 단계에 "무엇을 하면 끝인지"를 적었다.** 검증은 VM tty1만
쓰고, 화면·클릭은 사용자만 볼 수 있다 (HANDOVER.md §3).

---

## 0. (먼저, 5분) 로그아웃 `windows=0`을 확정한다

지금 상태로는 "사용자가 kate를 띄워 뒀는데 로그아웃에 창이 0개로 찍혔다"가
코드 버그인지 로그를 잘못 본 것인지 **모른다** (CURRENT_STATUS.md §3).

1. `compositor/src/pokidee.c`의 `xdg_toplevel_map`에서 `toplevel->mapped = true;`
   옆에 로그 한 줄:
   ```c
   wlr_log(WLR_INFO, "toplevel mapped (%d windows)",
       wl_list_length(&toplevel->server->toplevels));
   ```
2. 커밋·push → 사용자가 VM에서 `./run.sh`
3. 사용자: kate를 띄우고 **Log Out**을 누른다
4. 확인: `/tmp/pokidee-run.log`에서 `toplevel mapped (N windows)`의 N과
   `session: logout requested (windows=M)`의 M을 비교한다

**끝나는 조건:** 두 값이 맞으면 코드는 정상이다 (로그를 잘못 본 것). 어긋나면
그때 진짜 버그를 판다. **이 확인 없이 추측으로 고치지 않는다.**

---

## 1. 독 말풍선을 Canvas로 다시 그린다 (사용자 불만이 남은 것)

레퍼런스 실측값과 검증된 paint 함수는 `tools/qmlrender/label-example.qml`에 있다.
**그 파일을 그대로 옮기는 일이지, 새로 설계하는 일이 아니다.**

1. `Theme.qml` — `labelShadow: "#000000"`, `labelTailTip: 2` 추가,
   `labelTail`을 `10` → `6`으로 (의미가 바뀐다: 회전 사각형 한 변 → **꼬리 반폭**,
   45도라 높이와 같다). 주석도 새 의미로 고친다
2. `Dock.qml` — `label` Item 안에서 `bubble` Rectangle, `labelTail` Item, 클립
   트릭을 전부 걷어내고 **Canvas 하나 + Text**로 바꾼다.
   `width: Math.round(labelText.width) + 2 * labelPadH + 2 * slack` (정렬 필수),
   `x: Math.round((parent.width - width) / 2)`,
   Text는 `anchors.verticalCenterOffset: -theme.labelTail / 2`
3. **개발 기계에서 먼저 본다:**
   ```sh
   make -C tools/qmlrender
   QT_QPA_PLATFORM=offscreen QT_QUICK_BACKEND=software \
     ./tools/qmlrender/qmlrender tools/qmlrender/label-example.qml /tmp/label.png
   ```
   좌우를 스캔해 `0,0,0 / 192,192,192 / 45,45,45`가 나오는지 본다 (레퍼런스와 같은 값)
4. 커밋·push → 사용자가 VM에서 독 아이콘에 마우스를 올려 확인

**끝나는 조건:** 사용자가 "꼬리가 레퍼런스와 같다"고 한다.
**주의:** 폰트가 달라 글자 폭은 개발 기계와 VM이 다르다 — 말풍선 크기는 VM에서 본다.

---

## 2. M6 4단계 — 컴포지터가 창 제어 요청을 청취한다

`wlr_foreign_toplevel_handle_v1_set_minimized/maximized`(컴포지터→셸 통지)는 요청
신호를 **발생시키지 않는다.** 클라이언트의 프로토콜 요청만 `request_minimize` /
`request_maximize`를 발생시킨다 (해제도 같은 신호에 `bool = false`).

1. `pokidee.c`의 `foreign_toplevel_request_activate` 옆에 핸들러 둘을 더한다
   (`data`가 이벤트 구조체다: `event->minimized` / `event->maximized`를 꺼내
   이미 있는 `toplevel_set_minimized/maximized(toplevel, bool)`에 넘긴다)
2. `struct pokidee_toplevel`에 `struct wl_listener` 둘 추가 (`foreign_*` 관례)
3. **같은 커밋에서** `xdg_toplevel_destroy`의 `wl_list_remove` 묶음에 그 둘을 넣는다
   — wlroots가 `request_*` 리스너 리스트가 비어 있기를 assert한다. 빠뜨리면 매
   종료마다 SIGABRT (`plan.md` 함정 #2)

**끝나는 조건:** 컴포지터 로그에 `foreign: minimize …` / `maximize …`가 찍힌다.
5단계(셸 invokable)가 없으면 아직 아무도 이 요청을 보내지 않으므로, 확인은
`Alt+F9`/`Alt+F10` 경로로 하거나 로그만 보고 넘어간다.

---

## 3. M6 5단계 — `WindowList` 확장

- `Window`에 `activated` 추가 (`handleStateCb`가 `STATE_MINIMIZED`만 읽는데
  `STATE_ACTIVATED`도 읽는다 — state는 바뀐 비트가 아니라 **전체 목록**으로 온다)
- `Q_PROPERTY(QString activeApp)` + `Q_PROPERTY(bool minimizedExists)`.
  **QML은 함수 호출을 의존성으로 잡지 못하므로 프로퍼티여야 한다** (`plan.md` 함정 #8)
- `refresh()`의 조기 반환 `if (apps == m_runningApps) return;`을 세 값 비교로 넓힌다
  — 안 그러면 활성 창만 바뀌었을 때 앱 이름이 안 바뀐다
- `Q_INVOKABLE`: `minimizeApp`·`closeApp`·`hideOthers`·`showAll`
  (`activateApp`과 같은 모양: `m_windows`를 돌며 요청 → `wl_display_flush`)

**먼저 고칠 것:** `focus_layer_surface`가 이전 창의 foreign 핸들 `activated`를
false로 되돌리지 않는다 (`pokidee.c:415-417`). `activated`를 소비하는 코드를 만드는
순간 드러난다 (상단바로 포커스가 가면 독 하이라이트가 남는다). `focus_toplevel`·
`unfocus_toplevel`과 같은 일을 손으로 세 번째 적은 자리다 — CODE_HEALTH.md 참고.

**끝나는 조건:** 셸 로그에 창 전환마다 `activeApp`이 바뀐다.

---

## 4. M6 6단계 — 상단바 앱 이름 자리

- `root.menus` **앞에** 앱 이름 항목을 붙인다 (앱이 없으면 데스크톱 → `"Finder"`)
- 그 메뉴의 항목은 **셸이 합성한다** (앱은 dbusmenu로 File/Edit/…만 준다):

  | 항목 | 바로가기 | 동작 | 비활성 조건 |
  |---|---|---|---|
  | `Hide <이름>` | `⌘H` | `windows.minimizeApp(activeApp)` | 활성 앱 없음 |
  | `Hide Others` | `⌥⌘H` | `windows.hideOthers(activeApp)` | 활성 앱 없음 |
  | `Show All` | — | `windows.showAll()` | 최소화된 창 없음 |
  | `Quit <이름>` | `⌘Q` | `windows.closeApp(activeApp)` | 활성 앱 없음 |

- `About` / `Preferences…` / `Services ▸`는 **넣지 않는다** (각각 정보 창·설정
  패널·서브메뉴가 필요한데 우리에게 셋 다 없다)
- `activate()`의 `appleAction` 분기를 그대로 쓴다 → 이름만 `shellAction`으로 바꾼다
- 바로가기 열: 오른쪽 끝을 `menuPadRight`에 붙이고 글자는 그 왼쪽에서 멈춘다.
  **dbusmenu `shortcut` 파싱은 하지 않는다** (6개 문자열을 직접 넣는다)
- 레퍼런스 실측은 `plan.md` M6 절 표에 있다 (드롭다운 위젯은 그대로 재사용 가능 —
  새로 알아낸 것은 바로가기 열이 **오른쪽 정렬**이라는 것 하나뿐)

**끝나는 조건:** 사용자가 "Hide / Hide Others / Show All / Quit이 동작한다"고 한다.

---

## 5. M6 7단계 — `plan.md`에 반영

이 문서들(CURRENT_STATUS·NEXT_STEPS)은 임시다. 작업이 끝나면 **`plan.md`가 정본**이
되도록 옮긴다:

- `## 마일스톤 진행 상황`에 **M6 절** 추가, M5의 "상단바 앱 이름 자리" 항목을 닫는다
- `## 겪은 함정`에 추가: **foreign-toplevel 요청은 컴포지터가 청취해야 의미가 있다**
  + **`wl_display_terminate`가 유일한 종료 경로**라는 사실
  + **map 전의 창을 활성화하면 죽는다** (`bd41d11`) — 핸들은 생성 시, 목록은 map 시
  + `## 겪은 함정 #16`의 문장이 지금 코드와 어긋난다 (CODE_HEALTH.md 참고)
- `## 디버깅 기록`에 이번 실측(앱 메뉴 치수 전부 일치, 말풍선 윤곽선 2px)을 남긴다

---

## 6. 코드 건강검진에서 남긴 것 (급하지 않음)

`CODE_HEALTH.md`에 심각도순으로 정리해 뒀다. 손대야 할 시점이 오는 것:

- **`AppMenu::refreshMenu()`의 disconnect가 항상 빗나간다** (구독 누수) — 메뉴를
  건드릴 일이 있을 때 같이 고친다
- **`focus_layer_surface`의 activated 누락** — M6 5단계 전에 (위 §3)
- Wayland 부트스트랩 3벌 복제 / `toplevel_output`·`cursor_output` 중복 — 나중

---

## 7. 나중 (사용자 결정 사항)

- **파이어폭스 버튼** — GTK 설정을 Pokidee가 직접 제공하는 일과 함께.
  **WhiteSur 라이선스 확인이 먼저** (CURRENT_STATUS.md §4)
- **서브메뉴**(`Services ▸`) / **긴 메뉴 스크롤** — 둘 다 "layer surface를 첫
  commit 이후에 다시 configure하는 일"에 걸려 있다. 별개 작업
- **바탕화면 우클릭 메뉴** — M6이 만든 창 제어(닫기·최소화)를 재사용하므로 M6 뒤
- **독 아이콘의 창 상태 구분** (보이는 창 vs 최소화된 창만) — 5단계의
  `minimizedExists`가 그 재료다. `plan.md` "나중에 할 것"에 원하는 모습이 적혀 있다
- **애플 자리 아이콘** — 사용자가 아이콘을 주면 `TopBar.qml`의 흰 원이 Image가 된다
- **폰트** — 사용자가 macOS 비슷한 폰트를 주면 `Theme.qml`의 `font.family` 한 줄
