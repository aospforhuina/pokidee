# 코딩 규칙 · 매 세션 상기

이 문서는 **"새 코드를 작성할 때"** 매번 지키는 규칙이다. `docs/pitfalls.md`(겪은
지뢰 목록)와 달리, 이건 **반복된 실수의 패턴과 그 올바른 작성법**을 세션 시작 때
떠올리기 위한 것. 코드를 쓰기 전에 1절은 반드시 다시 본다.

> 규칙: 세션을 새로 시작하면 **이 문서를 먼저 읽는다 (1절 필수)**.
> 이 문서의 요점은 지속 메모리(`MEMORY.md`)에도 등록돼 있어 세션 시작 시 함께 얹힌다.

---

## 1절 — 반복된 실수의 패턴 (재발 방지 핵심)

아래는 이 저장소에서 **실제로 한 번 이상 반복된** 실수다. 새 코드를 쓸 때 이 패턴이
보이면 즉시 멈추고 올바른 방식을 따른다.

### 함정 #8 · QML 바인딩에 함수 호출을 쓰지 않는다 → 프로퍼티로 내보낸다 [3회 반복]
- **증상:** QML 바인딩(`property: 식`)에서 `xxx()` 함수 호출을 쓰면, 그 함수가 읽는
  값이 나중에 바뀌어도 **바인딩이 다시 평가되지 않는다.** 화면이 항상 셸이 뜬 순간의
  값으로 고정된다.
- **왜:** QML은 **프로퍼티 읽기만** 의존성으로 잡고, 함수 호출은 의존성으로
  잡지 못한다.
- **이 저장소의 실제 사례 (3회 반복):**
  - M3: `b1f6927` — rowCount 함수를 바인딩에 씀
  - M5: appmenu 목록
  - M6: WindowList — `activeApp`·`minimizedExists`를 프로퍼티로 내보내야 했다
  - **살아있는 사례 (수정 보류, known-tech-debt ①):** `TopBar.qml` 데스크톱
    "Window" 목록이 `windowItems()` 함수 호출 때문에 셸 시작 시점에 고정된다.
- **올바른 방식:** 컨텍스트에서 내보내는 값은 **프로퍼티**로 만든다.
  ```qml
  // 나쁨 — windowItems() 함수 호출이 의존성으로 안 잡힘
  menus: root.desktop ? root.desktopMenus : appMenu.menus
  // 좋음 — properties.activeApp 처럼 프로퍼티가 의존성으로 잡힘
  runningApps: windows.runningApps
  ```
- **재발 감지:** 바인딩 안에 `something()` 호출이 보이면 즉시 프로퍼티로 고친다.

### 함정 #7·#9·M7 · 직관과 다른 컬렉션·필드 순서를 문서로 확인한다
- `wl_list_insert`는 **맨 앞**에 넣는다 → `toplevels.prev`가 가장 오래된 포커스.
- GTK `button-layout`은 **콜론 뒤가 창 오른쪽 모서리** (macOS 반대).
- `fx_corner_radii` 필드 순서는 `top_left, top_right, bottom_right, bottom_left`.
- 순서에 대한 직관은 믿지 말고 문서/정의를 확인한다.

### 함정 #20 · 표면이 사라지면 wlroots가 먼저 키보드 포커스를 비운다
- `xdg_toplevel_unmap` 시점엔 `seat->keyboard_state.focused_surface`가 **이미
  NULL**일 수 있다. `focused_toplevel() == toplevel`만으로 물으면 "이 창이 앞에
  있었나?"에 **false**가 나온다.
- NULL을 직접 본다: `focused_surface == NULL || focused_toplevel() == toplevel`.
- **"아무도 없음"과 "셸이 본다"를 구분하지 못한다.**

### 함정 #18 · D-Bus 시그니처는 정확히 일치해야 슬롯에 닿는다
- 인자 타입을 하나라도 축소(variant→int 등)하면 호출이 앱에 **도착해도** 슬롯이
  안 맞아 조용히 죽는다. `QVariant(0)`은 int32('i')로 실려 간다.
- variant가 필요한 자리에는 `QVariant::fromValue(QDBusVariant(QVariant(0)))`.

---

## 2절 — 코드 작성 순서 (How to write well)

1. **생각 먼저** — 가정을 명시하고, 헷갈리면 묻고, 단순한 길이 있으면 말한다.
   (CLAUDE.md 원칙 1)
2. **가장 단순한 해** — 요청 범위만. 추상화·설정·실패처리는 필요한 만큼만.
   (CLAUDE.md 원칙 2)
3. **이미 되는 방식 재사용** — 같은 방식이 저장소에 있으면 그것을 쓴다.
   단, **"베꼈다고 안전한 게 아니다"** (함정 #15): 기존 패턴을 따라간 것도
   검증 없이 확신하지 않는다.
4. **건드릴 것만** — 옆 코드를 구경으로 고치지 않는다. 내가 만든 미아만 치운다.
   (CLAUDE.md 원칙 3)
5. **검증 정의** — "이 코드는 어떻게 되는지 확인하나"를 먼저 정하고 구현한다.
   (CLAUDE.md 원칙 4)

---

## 3절 — 검증 경로

| 대상 | 개발 머신(ubuntu) | VM(tty1 루프) |
|---|---|---|
| 셸 QML | `qmllint` 기준선 92 (**새 종류 = 진짜**), `tools/qmlrender` | 화면 확인 |
| 컴포지터 C | **불가** (wlroots/scenefx 없음) | `run.sh` 루프에서만 |

- **마감 기준:** "사용자 화면 확인" 전엔 완료로 표기하지 않는다.
- pre-commit에서 컴포지터 빌드는 의존성이 있을 때만 켜진다 (없으면 VM에서 확인).

---

## 4절 — 미래 리팩터링 대상 (known tech debt)

`docs/known-tech-debt.md`에 좀 더 자세히 기록돼 있다. 아래는 이번에 고치지 않고
남긴 것들 — 다음 리팩터링 작업에서 본다.

- **① 데스크톱 "Window" 메뉴 시작 시 고정** — `shell/TopBar.qml:55-101,224`
  (함정 #8의 살아있는 사례). `toggleMenu`에서 desktop 메뉴 refresh.
- **② 포커스 비활성화 블록 3중 복제** — `compositor/src/perennis.c:371-386,
  434-444, 464-477`. 함수화.
- **③ `toplevel_output()`/`cursor_output()` 중복** — `perennis.c:1884-1915`.
  좌표 원만 다른 두 함수를 하나로.