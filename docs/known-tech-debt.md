# 알려진 기술 부채 (known tech debt)

코드 퀄리티 진단(2026-11-10)이 확인한, 고칠 가치가 있으나 **아직 고치지 않은**
것들. 작업 흐름을 방해하지 않으려고 여기 기록만 해 둔다. 다음 리팩터링 작업에서
이 목록을 본다.

이 문서는 **한다·안 한다** 결정이 아니다. 각 항목은 진단 근거(파일:줄)와 왜
고쳐야 하는지를 담았고, 실제 수정 여부는 그때 사용자가 정한다.

---

## 고칠 가치 있는 결함 (우선순위 순)

### ① 데스크톱 "Window" 메뉴가 시작 시점 창 목록으로 고정된다 (QML 함정 #8)
- **증상:** `shell/TopBar.qml`의 `menus` 프로퍼티(55-58)가 `root.desktop ?
  root.desktopMenus : appMenu.menus`로 변환된다. `desktopMenus`(67-70)는
  `root.windowItems()`(87-101) **함수 호출**을 값으로 갖는데, 함수 호출은 의존성
  추적이 안 돼 `windows.runningApps`가 나중에 바뀌어도 재평가되지 않는다.
  `toggleMenu`의 refresh 가드(224)도 `!root.desktop`일 때만 `appMenu.refresh()`를
  불러, 데스크톱 "Window" 목록은 셸이 뜬 순간의 창 목록에 고정된다. 뒤에 켠 앱이
  목록에 영영 안 뜬다.
- **위치:** `shell/TopBar.qml:55-58, 67-101, 224`
- **왜 고쳐야:** 사용자 눈에 보이는 동작 버그. 함수 호출을 바인딩에 쓰지 말고
  프로퍼티로, 또는 열 때(메뉴 토글 시) 다시 평가하면 된다.
- **수정 방향 (나중에):** `toggleMenu`에서 데스크톱 쪽도 refresh, 또는
  desktopMenus를 의존성 잡히는 프로퍼티 기반으로.

### ② 포커스 "이전 창 비활성화" 논리가 3중 복제 (C)
- **증상:** 같은 블록(`wlr_xdg_toplevel_set_activated(false)` + foreign handle
  비활성)이 `focus_toplevel`(371-386), `unfocus_toplevel`(434-444),
  `focus_layer_surface`(464-477) 세 곳에 거의 그대로 반복된다. 코드 주석
  (468-476)이 "이 한 줄이 세 번째 사본에서 빠져 있었다"고 인정 — 과거에 비활성
  알림이 빠져 독 마크가 남는 버그가 실제로 여기서 났다.
- **위치:** `compositor/src/perennis.c:371-386, 434-444, 464-477`
- **왜 고쳐야:** 손으로 세 번 적는 나머지 한 곳에서 또 빠질 위험. 함수 하나로.
- **수정 방향 (나중에):** "창 비활성화" 한 함수로 묶고 세 곳이 호출.

### ③ `toplevel_output()`과 `cursor_output()`이 거의 같은 함수 (C)
- **증상:** 좌표 원(창 노드 vs 커서) 하나만 빼고 나머지 — 위치 조회, fallback
  마지막 출력 — 가 동일하다.
- **위치:** `compositor/src/perennis.c:1884-1899`(toplevel_output),
  `1903-1915`(cursor_output)
- **왜 고쳐야:** 순수 중복. 좌표(x, y)를 인자로 받는 하나로 합칠 수 있다.
- **수정 방향 (나중에):** 두 함수를 `output_at(x, y)` 비슷한 하나로.

---

## 언급 대상 (다음 리팩터링에서 볼 가치, 우선순위 낮음)

### 데드 필드 `perennis_appmenu::resource`
- 대입만 있고(2688) 읽는 곳이 없음(읽히는 `->resource`는 `shell->resource`).
- `compositor/src/perennis.c:238, 2688`. 삭제는 사용자 결정.

### 낡은 디버그 줄 `qInfo`
- `shell/main.cpp:407` — 활성 앱 변경 시그널마다 `qInfo("perennis-shell: active
  app -> ...")`. 상단바가 이제 이 값을 실제로 쓴다(TopBar `activeAppName`) —
  진단 목적이 끝났다. 삭제 후보(사용자 결정).

### About 폭 360 토큰화
- `shell/About.qml:46` `width: 360`, `spacing: 6`을 Theme.qml 토큰으로.
- Theme.qml이 "디자인을 고칠 때 이 파일만 보도록 리터럴을 두지 않는다"는 자기
  잣대와 어긋난다. 토큰 하나 추가면 충분.

### 타이틀바 높이 22 카플링 (C ↔ QML)
- `#define TITLEBAR_H 22`(perennis.c:256)와 `barHeight: 22`(Theme.qml:57)가
  같아야 하는데 두 언어라 공유 토큰이 없다. 양쪽 주석이 이미 "둘 다 고쳐라"를
  명시 — 어긋나면 최대화 클릭 적중(col: 959, 1021)과 배치가 조용히 틀어진다.
- 구조상 공유 수단이 마땅찮아 검증/주석 수준 개선만 가능.

---

## 건강한 것 (건드리지 말 것 — 되돌아보는 기록)

- **Theme.qml 토큰 집중** — 색·크기가 한 파일, 실측 근거 기록. 최고의 설계.
- **과설계 부재** — 단일 사용처를 감싼 함수가 거의 없다. "simplicity first" 유지.
- **주석의 질** — "왜"를 한국어로 상세 기록, 실패 시도와 실측 근거 포함. 최고 자산.
- **데드코드 의식** — "언급만, 삭제는 요청 후"가 지켜진다. 방치된 죽은 코드 없음.
- **일관성** — C 탭(wlroots), C++/QML 4-스페이스. TODO/FIXME/주석처리 코드 없음.