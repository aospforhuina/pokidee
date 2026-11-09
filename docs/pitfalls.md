# 겪은 함정 (다시 빠지지 않게)

한 번 밟은 지뢰 목록. 같은 실수를 반복하지 않으려고 남긴다.
새 함정을 만나면 여기 번호를 이어 붙인다.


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
