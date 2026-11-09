# 디버깅 기록

원인을 어떻게 찾았는지의 기록. 재현 절차와 진단 도구가 남아 있다.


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
