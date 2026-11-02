# 코드 건강검진 — 2026-11-02

저장소 전체를 읽고 정리한 기술 부채 목록. **근거가 확인된 것만 적었다** —
근거 없는 추측은 "확인 필요"로 따로 모았다. 심각도순.

읽은 범위: `compositor/src/pokidee.c` (2,650줄), `shell/main.cpp`, `shell/*.qml`,
`Makefile` 3개, `run.sh`·`session.sh`·`push-logs.sh`, `tools/`.

먼저 확인한 것 (문제 없음):

- 생성물(`shell/*-protocol.[hc]`, `*.o`, `*.moc`, 바이너리)은 전부 `.gitignore`에 있다
- `shell/Makefile`이 `../compositor/protocol/*.xml`을 직접 보므로 **프로토콜 계약은
  단일 출처**다 (XML과 생성물이 갈라질 수 없다)
- `Theme.qml`의 토큰 43개가 전부 참조된다 (죽은 토큰 없음)

---

## 고쳤다 — map 전의 창을 활성화하면 컴포지터가 죽던 것

**`bd41d11`** · `compositor/src/pokidee.c` `focus_toplevel`

- 셸은 창의 foreign 핸들을 **창 생성 시**(`server_new_xdg_toplevel`)에 받고,
  `set_app_id`도 그 전에 온다(`foreign_toplevel_set_app_id`, `:1722`). map은 그보다
  한 단계 뒤다.
- `WindowList::runningApps`는 **map 여부를 보지 않는다** (`shell/main.cpp:293-300`) —
  app_id가 있으면 독에 밑줄이 그어진다. 즉 **막 뜨기 시작한 앱의 아이콘을 누르면**
  `activate` 요청이 컴포지터에 도착한다.
- `focus_toplevel`은 `wl_list_remove(&toplevel->link)`를 무조건 불렀는데, 아직
  map하지 않은 창의 `link`는 `calloc`이 남긴 `{NULL, NULL}`이다. libwayland의
  `wl_list_remove`는 `elm->prev->next`를 먼저 건드리므로 **NULL 역참조 = segfault**.
- `mapped` 플래그를 두고 리스트 순서 바꾸기를 그 안에서만 한다. 리스트에 있는
  창에 대해서는 동작이 전과 완전히 같다.

---

## 중간 — 고칠 시점이 오면 고친다

### 1. `AppMenu::refreshMenu()`의 구독 해제가 항상 빗나간다 (구독 누수)

`shell/main.cpp:623-624`, `:629`, `:641-643`, `:651-653`

`menuChangedCb`가 `m_service`/`m_objectPath`를 **먼저** 새 값으로 바꾼 뒤
`refreshMenu()`를 부른다. 그 함수 첫 줄의 `disconnect(...)`는 주석("이전 앱의 갱신
알림은 더 필요 없다")과 달리 **이미 새 주소**를 대상으로 하므로 아무것도 해제하지
못한다. 결과:

- 앱을 전환할 때마다 **이전 앱의 `LayoutUpdated` 구독이 쌓인다**
- 그 신호가 오면 현재 `m_service`(다른 앱)를 다시 읽는다 — 불필요한 D-Bus 왕복

**고치는 법:** 이전 service/path를 지역 변수로 들고 있다가 그 값으로 disconnect한다
(3줄). 화면에 드러나는 증상이 없어 지금은 급하지 않다.
**위험:** 낮음. 다만 메뉴 동작이라 VM 확인은 필요하다.

### 2. `focus_layer_surface`가 이전 창의 `activated`를 되돌리지 않는다

`compositor/src/pokidee.c:415-417` (비교: `:322-328` `focus_toplevel`, `:380-386` `unfocus_toplevel`)

"이전 표면 비활성화" 블록이 **세 곳에 손으로** 적혀 있는데, 세 번째 사본에서
`wlr_foreign_toplevel_handle_v1_set_activated(prev->handle, false)`가 빠졌다.
`unfocus_toplevel`의 주석(`:373-375`)이 "손으로 적으면 마지막 것을 빠뜨린다"고
스스로 적어 둔 그 실수가 세 번째 사본에서 재발한 것이다.

**지금은 드러나지 않는다** — 셸이 아직 `activated`를 읽지 않기 때문이다.
**M6 5단계에서 `activated`를 소비하는 순간 드러난다** (상단바로 포커스가 가면
독 하이라이트가 남는다). 그러므로 **5단계 전에** 고친다.
**고치는 법:** 헬퍼 하나로 모으고 세 곳이 그걸 쓰게 한다 (동작이 바뀔 수 있으니
화면 확인 필요).

---

## 낮음 — 정리 수준

### 3. Wayland 부트스트랩이 세 클래스에 복제돼 있다
`shell/main.cpp:210-240` (`WindowList`), `:548-574` (`AppMenu`), `:756-773` (`Session`)

세 클래스가 각각 `wl_display_connect`로 **별도 연결**을 열고, registry 등록 +
정적 콜백 쌍 + `m_display/m_registry/m_notifier` 필드 + 소멸자 정리 순서를 반복한다.
`:230-237`과 `:566-573`은 문자 그대로 같은 QSocketNotifier 람다다.

**연결을 하나로 합치는 것은 하지 않는다** — 세 연결의 roundtrip/flush 요구가 다르다는
근거가 주석에 이미 있다(`:561-564`, `:769-772`). 공통 부분만 묶는 정도.

### 4. `toplevel_output()`과 `cursor_output()`이 거의 같다
`compositor/src/pokidee.c:1447`, `:1466`

둘 다 "layout에서 좌표의 출력을 찾고, 없으면 `outputs`의 첫 번째로 폴백"이다
(폴백 4줄이 두 번 적혀 있다). 차이는 좌표가 창 노드냐 커서냐뿐 — 한쪽만 고치면 갈라진다.

### 5. `wl_resource_create` NULL 검사가 두 곳 빠져 있다
`compositor/src/pokidee.c:2207` (`appmenu_manager_handle_create`), `:2299` (`appmenu_bind`)

같은 파일의 `appmenu_shell_bind:2281`과 `session_bind:2348`은 NULL을 검사해
`wl_client_post_no_memory`를 보낸다. 이 두 곳은 결과를 그대로
`wl_resource_set_implementation`에 넘겨 OOM 시 NULL 역참조가 된다 (두 줄).

### 6. `server_new_keyboard`가 할당·키맵 실패를 확인하지 않는다
`compositor/src/pokidee.c:555-568`

`calloc`, `xkb_context_new`, `xkb_keymap_new_from_names` 결과를 무검사로 쓴다.
`wlr_keyboard_set_keymap(wlr_keyboard, NULL)`로 이어질 수 있다. 확률은 낮지만
입력 장치 생성 경로다.

### 7. `assert(parent != NULL)` — 잘못된 팝업 하나로 컴포지터가 abort
`compositor/src/pokidee.c:1948` (tinywl에서 물려받음)

wlroots가 부모 타입을 먼저 검증한다면 도달 불가일 수 있어 "확인 필요"에도 걸친다.
`assert` → `if (parent == NULL) return;`이면 위험 자체가 사라진다.

### 8. 쓰이지 않는 QML id 3개
`shell/Dock.qml:76` (`slab`), `shell/Dock.qml:120` (`tap`), `shell/TopBar.qml:386` (`dropdown`)

선언 외에 파일 어디에서도 참조되지 않는다 (grep 확인). 동작 영향 없음.

### 9. `main()` 초기화 실패 경로가 `wl_display`를 정리하지 않는다
`compositor/src/pokidee.c:2398` (`wl_display_create()` 반환값 무검사),
`:2405`, `:2417`, `:2430` (`return 1`만 하고 `wl_display_destroy` 없음)

프로세스가 곧 끝나므로 실질 누수는 아니다 (tinywl에서 물려받은 모양).

### 10. `About.qml`의 하드코딩과 토큰 차용
`shell/About.qml:46` (`width: 360`), `:49` (`padV: theme.dockPad * 2`)

`Theme.qml:3`의 규칙("다른 QML에는 리터럴을 두지 않는다")과 어긋나는 리터럴이
About에만 있다. `padV`는 주석이 스스로 "마땅한 토큰이 없어 독 여백을 빌려 쓴다"고
적은 임시방편 — Theme에 About용 폭·패딩 토큰이 없다는 뜻이다.

### 11. 타이틀바 높이가 두 곳에 (문서화된 중복)
`compositor/src/pokidee.c:218` (`#define TITLEBAR_H 22`) ↔ `shell/Theme.qml:39` (`barHeight: 22`)

양쪽 주석이 서로를 가리키며 "함께 바꿔라"고 적어 뒀다. 지금 값은 맞다.
같은 성질의 것이 하나 더 있다: Dock의 `reservedHeight`(`Dock.qml:51`)와 컴포지터의
`output_usable_area`(exclusionZone)가 맞물리는데 그 관계도 상수 두 곳에 흩어져 있다.

---

## 문서가 코드와 어긋난 곳

### 12. `plan.md` 함정 #16의 문장이 낡았다
`plan.md:520-524`

"`wl_list_insert(&server->toplevels, ...)`는 `server_new_xdg_toplevel`이 아니라
`focus_toplevel`에 있다"고 적혀 있는데, 지금은 **`xdg_toplevel_map`**(`:1193`)에 있다
(`focus_toplevel`도 순서를 바꾸며 다시 넣는다). 함정의 결론("창을 만드는 시점에
`toplevel_for_surface()`로 찾으면 실패한다")은 여전히 맞지만, 문장 자체는 사실이 아니다.
`shell` 쪽 주석도 같은 문장을 반복한다 — `pokidee.c:2130-2136`
(`appmenu_bind_window`: "focus is what puts a window on server->toplevels").

**주의:** 이 항목은 이번 로그아웃 `windows=0` 조사에서 실제로 혼동을 일으켰다.

### 13. 레퍼런스 경로가 저장소에 없다
`shell/Theme.qml:10,23,71` → `refs/mojave/screenshots`

실측값의 출처로 세 번 인용되지만 `refs/`는 저장소에 없다(개발 기계의
`~/refs/mojave/screenshots/`). 값 자체를 검증할 길이 없다는 뜻이고, 새 기계에서는
스크린샷을 다시 받아야 한다. 문서에 그 사실을 한 줄 적어 두는 편이 낫다.

---

## 확인 필요 (판정하지 못한 것)

### A. `appmenu_surface_destroy`와 `xdg_toplevel_destroy`의 순서 — 잠재적 use-after-free
`compositor/src/pokidee.c:2135-2140` (`appmenu_surface_destroy`가 `appmenu->toplevel`을 읽음),
`:1266-1296` (`xdg_toplevel_destroy`가 `toplevel`을 free)

`appmenu`는 `wlr_surface->events.destroy`에, `pokidee_toplevel`은
`xdg_toplevel->events.destroy`에 각각 리스너를 둔다. **두 이벤트의 발생 순서를
저장소 안에서 알 수 없다.** wlroots가 wlr_surface destroy를 먼저 emit하면 안전하고
(코드 주석이 이 순서를 가정한다), 반대면 `:2136`이 이미 해제된 메모리를 읽는다.
`xdg_toplevel_destroy`에는 appmenu 쪽 포인터를 끊는 코드가 없다.

**왜 못 정했나:** 이 개발 기계에 wlroots 헤더·소스가 없다 (`pkg-config wlroots-0.20`
실패). VM 빌드 환경에서 wlroots 소스의 emit 순서를 보거나, 두 리스너에 로그를 찍어
호출 순서를 관측하면 판정된다.
**순서와 무관하게 만드는 수정:** `xdg_toplevel_destroy`에서 연결된 appmenu의
`toplevel`을 NULL로 끊는다 (대칭 정리).

### B. `assert(parent != NULL)`이 실제로 도달 가능한가
`compositor/src/pokidee.c:1948`. xdg-shell 프로토콜상 `xdg_popup.create`의 부모는
`xdg_surface`여야 하므로 wlroots가 먼저 프로토콜 에러를 낼 가능성이 크다.
wlroots 소스가 없어 "불가능하다"고 단정하지 못한다. 위험은 낮게 본다.

### C. "unmap됐지만 살아 있는 xdg_toplevel"이 실제로 존재하는가

`bd41d11`로 고친 크래시에는 두 번째 경로가 있다: 클라이언트가 xdg_toplevel을
파괴하지 않고 surface만 unmap하면(`:1234`에서 리스트에서 빠지고 `mapped = false`),
foreign 핸들은 남아 독에 밑줄이 그대로 있고, 그 아이콘을 누르면 같은 자리로 온다.
그 경로는 이제 **가드에 걸려 아무 일도 일어나지 않는다** (죽지 않는다). 다만 그런
상태가 실제로 흔한지, wlroots가 unmap 후 핸들을 유지하는지는 확인하지 못했다.

---

## 하지 않기로 한 것

- **중첩 X11 검증** — 폐기된 접근. 다시 제안하지 않는다.
- **셸의 Wayland 연결 3개를 하나로 합치기** — 어느 마일스톤의 요구도 아니고,
  roundtrip/flush 요구가 달라서 합치면 조용한 회귀가 날 자리가 여러 곳이다.
- **컴포지터가 파이어폭스에 장식을 붙이기** — 프로토콜상 불가능 (HANDOVER.md §4).
- **스타일 정리** (이름·들여쓰기·주석 밀도) — 이 저장소는 한국어 주석과 탭 들여쓰기를
  의도적으로 쓴다. 손대지 않는다.
