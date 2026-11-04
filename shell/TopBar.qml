pragma ComponentBehavior: Bound

// Perennis 상단바 — macOS 메뉴바 자리.
//
// 왼쪽은 앱 이름과 **앞에 있는 창의 실제 메뉴**, 오른쪽은 상태 아이콘과 시계.
// 메뉴는 컴포지터가 "지금 앞에 있는 창의 메뉴가 어디 있는지"를 밀어주면
// appMenu가 D-Bus로 읽어 온 것이다 (main.cpp의 AppMenu). 앞에 그런 앱이 없으면
// (창이 없거나 foot처럼 메뉴가 없는 앱이면) 셸이 자기 데스크톱 메뉴를 든다 —
// macOS의 파인더 자리다. 전부 커스텀 드로잉이다.
//
// 표면 높이: 컴포지터는 layer surface를 첫 commit에서만 configure하므로
// (perennis.c의 layer_surface_handle_commit) 메뉴가 열릴 때 표면을 늘릴 방법이
// 없다. 그래서 처음부터 띠 + 드롭다운 자리만큼 잡아 두고, 입력만 마스크로
// 좁힌다 — Dock이 라벨 띠를 미리 확보해 두는 것과 같다. 창 배치에 쓰는
// exclusionZone은 띠 높이 그대로다: 늘리면 창이 그만큼 아래에서 시작한다.
//
// 색·크기는 Theme에 있다 (main.qml이 초기 프로퍼티로 주입).
import QtQuick
import org.kde.layershell as LayerShell

Window {
    id: root

    required property QtObject theme
    required property QtObject apps
    // "Perennis 정보"가 띄우는 패널 (About.qml). 메뉴가 여는 것이라 참조를 들고 있다.
    required property QtObject about

    // 화면 위쪽 전체 폭. 위/왼쪽/오른쪽을 모두 앵커해야 폭이 화면을 채운다.
    LayerShell.Window.anchors: LayerShell.Window.AnchorTop
        | LayerShell.Window.AnchorLeft
        | LayerShell.Window.AnchorRight
    LayerShell.Window.layer: LayerShell.Window.LayerTop
    LayerShell.Window.exclusionZone: root.theme.barHeight // 창이 이 아래에 배치된다
    LayerShell.Window.keyboardInteractivity: LayerShell.Window.KeyboardInteractivityNone

    visible: true
    flags: Qt.FramelessWindowHint
    color: "transparent"

    height: root.theme.barHeight + root.theme.menuMaxHeight

    // 앞에 메뉴를 내놓을 앱이 없으면 컴포지터가 빈 주소를 보낸다 — 창이 하나도
    // 없을 때와, foot처럼 메뉴가 없는 앱이 앞에 있을 때 둘 다다.
    //
    // macOS는 그 자리에 **파인더**의 메뉴를 보여준다. 파인더가 그 자체로 앱이라
    // 자기 메뉴를 내놓기 때문이다. 우리는 그 자리에 앱이 없으므로 셸이 자기
    // 메뉴를 대신 든다 — 바가 비는 것보다 낫고, 항목도 실제로 동작한다.
    // (셸이 D-Bus로 자기 주소를 만들어 물려받는 방법도 있지만, 자기 자신에게
    // 왕복시킬 뿐이라 얻는 것이 없다.)
    readonly property bool desktop: appMenu.service.length === 0

    // 앱 이름 자리(index 0)가 **앞에** 붙는다. 그 메뉴만 셸이 합성하고 나머지는
    // 앱(또는 데스크톱)의 것이다 — 그래서 toggleMenu가 index 0을 따로 다룬다.
    readonly property var menus: [{
        label: root.activeAppName,
        children: root.appNameItems
    }].concat(root.desktop ? root.desktopMenus : appMenu.menus)

    // 앞에 있는 앱의 이름. 레퍼런스의 띠는 `[사과] Finder | File Edit …`이고
    // 앱 이름이 **첫 제목**이다 — 우리 상단바에는 그 자리가 없었다 (사과 자리
    // 다음이 곧바로 앱 메뉴였다). 앞에 창이 없으면 바탕화면이므로 "Finder"다:
    // 위 desktop 주석과 같은 이유로 셸이 파인더 자리를 대신한다.
    readonly property string activeAppName: windows.activeApp.length > 0
        ? root.apps.nameFor(windows.activeApp) : "Finder"

    readonly property var desktopMenus: [
        { label: "File", children: root.newWindowItems() },
        { label: "Window", children: root.windowItems() }
    ]

    // File — 독이 띄우는 것과 같은 앱을 새 창으로 연다 (Apps.qml이 유일한 목록).
    function newWindowItems() {
        var items = [];
        for (var i = 0; i < root.apps.launchable.length; ++i) {
            var app = root.apps.launchable[i];
            items.push({
                label: "New " + app.name, enabled: true, visible: true, separator: false,
                command: app.command, appId: ""
            });
        }
        return items;
    }

    // Window — 지금 창이 있는 앱들. 누르면 그 창이 앞으로 온다.
    // 하나도 없으면 회색 한 줄을 둔다: 빈 메뉴보다 "비어 있음"이 보이는 게 낫다.
    function windowItems() {
        var running = windows.runningApps;
        if (running.length === 0) {
            return [{ label: "No Windows", enabled: false, visible: true, separator: false,
                command: "", appId: "" }];
        }
        var items = [];
        for (var i = 0; i < running.length; ++i) {
            items.push({
                label: root.apps.nameFor(running[i]), enabled: true, visible: true,
                separator: false, command: "", appId: running[i]
            });
        }
        return items;
    }

    // 애플로고 자리 — macOS의  메뉴. 우리에게 실제로 있는 것만 둔다: 설정 패널도
    // App Store도 없다. "About This Mac"은 overlay layer surface 하나를 띄운다
    // (About.qml) — 창 관리가 없으니 그게 macOS의 정보 창에 가장 가깝다.
    //
    // 문구는 전부 영어다. 셸의 다른 글자(메뉴 제목·앱 이름)가 이미 영어인데 여기만
    // 한국어면 같은 메뉴 안에서 언어가 섞인다 (사용자 요청).
    //
    // 로그아웃은 session.logout()으로 컴포지터에 부탁한다. pkill이 아니라 이걸 타야
    // 창들이 정중히 닫히고 앱이 저장할 틈을 얻는다 (perennis-session-v1).
    // 재시작·종료·절전은 polkit 정책이 allow_active=yes라 암호 없이 동작한다 (VM 확인).
    readonly property var appleItems: [
        { label: "About This Mac", enabled: true, visible: true, separator: false,
            action: "about" },
        { label: "", enabled: false, visible: true, separator: true, action: "" },
        { label: "Sleep", enabled: true, visible: true, separator: false,
            action: "suspend" },
        { label: "Restart…", enabled: true, visible: true, separator: false,
            action: "reboot" },
        { label: "Shut Down…", enabled: true, visible: true, separator: false,
            action: "poweroff" },
        { label: "", enabled: false, visible: true, separator: true, action: "" },
        { label: "Log Out…", enabled: true, visible: true, separator: false,
            action: "logout" }
    ]

    // 앱 이름 자리의 메뉴는 **셸이 합성한다.** 앱은 자기 메뉴에 이걸 넣지 않는다
    // (dbusmenu로 오는 것은 File/Edit/… 뿐이다). macOS에는 그 자리에 About /
    // Preferences… / Services도 있지만 우리에게는 그것들이 없다 — 정보 창·설정
    // 패널·서브메뉴 셋 다. 동작하지 않는 항목을 늘어놓느니 빼는 게 낫다.
    //
    // 비활성 조건은 레퍼런스와 같다: 앞에 앱이 없으면(바탕화면) Hide·Hide Others·
    // Quit이 회색이고, 숨긴 창이 없으면 Show All이 회색이다.
    readonly property var appNameItems: {
        var hasApp = windows.activeApp.length > 0;
        var name = root.activeAppName;
        // 바로가기 글자는 앱이 준 dbusmenu의 shortcut을 읽은 것이 아니라 여기서
        // 직접 적은 것이다 (우리 몫은 이 네 항목뿐이다). ⌘·⌥는 **Pretendard에
        // 없는 글자**라 Qt가 다른 폰트로 넘겨 그린다 — 라벨과 획 굵기가 미묘하게
        // 다르다. 네모(□)로 나오지는 않는다 (렌더해 확인했다).
        return [
            { label: "Hide " + name, enabled: hasApp, visible: true, separator: false,
                action: "hide", shortcut: "⌘H" },
            { label: "Hide Others", enabled: hasApp, visible: true, separator: false,
                action: "hideOthers", shortcut: "⌥⌘H" },
            { label: "Show All", enabled: windows.minimizedExists, visible: true,
                separator: false, action: "showAll", shortcut: "" },
            { label: "", enabled: false, visible: true, separator: true, action: "",
                shortcut: "" },
            { label: "Quit " + name, enabled: hasApp, visible: true, separator: false,
                action: "quit", shortcut: "⌘Q" }
        ];
    }

    // 셸이 직접 처리하는 항목 — 애플로고 자리와 앱 이름 자리 둘 다. 앱에 보낼
    // D-Bus 주소가 없다는 점이 같아서 한 함수가 받는다.
    function shellAction(action) {
        if (action === "about") {
            root.about.open();
        } else if (action === "suspend") {
            launcher.launch("systemctl suspend");
        } else if (action === "reboot") {
            launcher.launch("systemctl reboot");
        } else if (action === "poweroff") {
            launcher.launch("systemctl poweroff");
        } else if (action === "logout") {
            session.logout();
        } else if (action === "hide") {
            windows.minimizeApp(windows.activeApp);
        } else if (action === "hideOthers") {
            windows.hideOthers(windows.activeApp);
        } else if (action === "showAll") {
            windows.showAll();
        } else if (action === "quit") {
            windows.closeApp(windows.activeApp);
        }
    }

    // 항목 하나를 실행한다. 앱이 내놓은 메뉴면 D-Bus로 그 앱에 알린다. 데스크톱
    // 메뉴·애플로고 자리·앱 이름 자리 메뉴는 애초에 셸의 것이므로 여기서 직접
    // 처리한다 — 그 항목들에는 D-Bus로 보낼 주소가 없다 (`action`이 표식이다).
    function activate(item) {
        if (item.action !== undefined) {
            root.shellAction(item.action);
        } else if (!root.desktop) {
            appMenu.click(item.id);
        } else if ((item.command || "").length > 0) {
            launcher.launch(item.command);
        } else if ((item.appId || "").length > 0) {
            windows.activateApp(item.appId);
        }
        root.closeMenus();
    }

    // 지금 열려 있는 최상위 메뉴. -1이면 닫힘.
    property int openIndex: -1
    // 열린 메뉴의 가로 위치(창 기준). 누를 때 한 번 계산해 둔다 — Repeater의
    // delegate는 밖에서 가리킬 수 없어서 열려 있는 동안만 유효한 값을 들고 있다.
    property real openX: 0

    // 애플로고 자리(시스템 메뉴)가 열려 있는가. openIndex와 따로 두는 이유는 그
    // 메뉴가 앱의 menus 목록 밖에 있기 때문이다. 둘은 서로 배타적이다.
    property bool appleOpen: false

    function closeMenus() {
        root.openIndex = -1;
        root.appleOpen = false;
    }

    // 제목을 눌렀다. 같은 것을 다시 누르면 닫고, 다른 것을 누르면 그쪽으로 옮긴다
    // (macOS와 같다 — 사용자 확인).
    function toggleMenu(x, index, apple) {
        var same = apple ? root.appleOpen : (root.openIndex === index);
        root.closeMenus();
        if (same) {
            return;
        }
        // 앱의 메뉴는 열 때마다 새로 읽는다. 앱이 자기 항목을 바꿔도(체크 토글 등)
        // 셸은 주소가 바뀌거나 LayoutUpdated가 오기 전까지 옛 상태를 들고 있다.
        // 열기 직전에 부르므로 화면에는 이미 새 목록이 들어온다 (D-Bus 왕복 한 번).
        // 데스크톱·애플로고 자리 메뉴는 셸이 직접 만드니 필요 없다.
        // 앱 이름 자리(index 0)도 마찬가지다 — 셸이 합성한 항목이라 읽을 것이 없다.
        if (!apple && !root.desktop && index > 0) {
            appMenu.refresh();
        }
        root.openX = x;
        if (apple) {
            root.appleOpen = true;
        } else {
            root.openIndex = index;
        }
    }

    // 지금 열려 있는 메뉴의 항목들. visible이 false인 것은 앱이 숨기라고 한 것이다.
    readonly property var openItems: {
        var items = [];
        if (root.appleOpen) {
            items = root.appleItems;
        } else if (root.openIndex >= 0 && root.openIndex < root.menus.length) {
            items = root.menus[root.openIndex].children;
        }
        return items.filter(function (item) {
            return item.visible;
        });
    }

    // 구분선은 항목보다 낮다 (실측 12 vs 19) — 그래서 세어서 더한다.
    //
    // 표면 높이가 menuMaxHeight에서 끊기므로 긴 메뉴는 잘린다. **항목 경계에서**
    // 멈춘다: 반쯤 걸친 항목을 그 자리에서 자르면 글자가 중간에 잘려 어설퍼
    // 보인다 (사용자 실측: View 30개). 넘치는 항목은 아예 안 그린다 — 아래
    // clip이 그대로 잘라 준다.
    readonly property int dropdownHeight: {
        var max = root.theme.menuMaxHeight;
        var height = 2 * root.theme.menuPadTop;
        for (var i = 0; i < root.openItems.length; ++i) {
            var item = root.openItems[i].separator
                ? root.theme.menuSeparatorHeight : root.theme.menuItemHeight;
            if (height + item > max) {
                break;
            }
            height += item;
        }
        return height;
    }

    // 입력 영역 (main.cpp의 WindowMask). 닫혀 있으면 띠만, 열려 있으면 표면 전체 —
    // 메뉴 밖을 누르면 닫히는 게 macOS 동작이라 그 클릭도 우리가 받아야 한다.
    function updateMask() {
        var open = root.openIndex >= 0 || root.appleOpen;
        var masked = open ? root.height : root.theme.barHeight;
        windowMask.setRects(root, [Qt.rect(0, 0, root.width, masked)]);
    }

    Component.onCompleted: root.updateMask()
    onOpenIndexChanged: root.updateMask()
    onAppleOpenChanged: root.updateMask()

    // 앱이 바뀌면 열려 있던 메뉴는 남의 것이다.
    Connections {
        target: appMenu

        function onMenuChanged() {
            root.closeMenus();
        }
    }

    // 메뉴가 열려 있을 때 그 밖을 누르면 닫는다. 띠와 드롭다운보다 아래에 깔린다.
    MouseArea {
        anchors.fill: parent
        enabled: root.openIndex >= 0 || root.appleOpen
        onClicked: root.closeMenus()
    }

    Rectangle {
        id: bar

        anchors.top: parent.top
        anchors.left: parent.left
        anchors.right: parent.right
        height: root.theme.barHeight
        color: root.theme.barSurface

        // 왼쪽: 앱 이름 + 메뉴 제목.
        //
        // `barPadding`(21)은 **글리프**의 왼쪽 끝이다 (레퍼런스 실측). 그런데
        // Row의 leftMargin은 **항목 상자**의 왼쪽 끝이라, 상자의 좌우 여백
        // (menuTitlePad)만큼 당겨야 글리프가 barPadding에 온다. 안 당기면
        // 글리프가 21이 아니라 31에 서고, 뒤따르는 제목이 전부 10px 밀린다
        // (실측: 사과 클릭 레퍼런스에서 글리프 x=21..33, "Finder" x=55..97,
        //  "File" x=117..137 — 우리는 31 / 65 / 127이었다).
        Row {
            anchors.left: parent.left
            anchors.leftMargin: root.theme.barPadding - root.theme.menuTitlePad
            anchors.top: parent.top
            height: parent.height
            spacing: 0

            // 로고 자리(레퍼런스의 사과 자리). 흰 원 대신 U+2726(✦)을 그린다
            // (사용자 결정 2026-11-04). 슬롯 폭은 글자의 advance width에 좌우
            // menuTitlePad를 더한 것 — 레퍼런스도 사과 글리프 좌우로 11/11이었다.
            Item {
                id: appleTitle

                height: parent.height
                width: appleMark.width + 2 * root.theme.menuTitlePad

                Rectangle {
                    anchors.fill: parent
                    color: root.appleOpen ? root.theme.menuHighlight : "transparent"
                }

                // 크기와 폴백 폰트 이야기는 Theme.qml의 appleMarkSize에 있다.
                Text {
                    id: appleMark
                    anchors.centerIn: parent
                    text: "\u2726"
                    color: root.theme.textPrimary
                    font.family: root.theme.fontFamily
                    font.pixelSize: root.theme.appleMarkSize
                }

                MouseArea {
                    anchors.fill: parent
                    onClicked: root.toggleMenu(
                        appleTitle.mapToItem(root.contentItem, 0, 0).x, -1, true)
                }
            }

            // 여기서부터 제목들이다. **앱 이름도 그중 하나다** (`menus`의 index 0) —
            // 따로 그리지 않는 이유는 인덱스를 두 벌로 만들지 않기 위해서다:
            // 하이라이트·드롭다운 위치·열린 메뉴가 전부 같은 index를 쓴다.
            //
            // 사과 자리와의 사이에 barSpacing을 두지 않는다 — **사과 자리도
            // 제목 중 하나다.** 레퍼런스의 하이라이트 상자 실측
            // (apple logo clicked.png · finder-dropmenu-clicked-on-finder.png):
            // 사과 상자 x=10..44, Finder 상자 x=45..106으로 **맞붙어 있다.**
            // 글자만 보면 사과 글리프 x=21..33, "Finder" x=55..97,
            // "File" x=117..137 — 사이 간격이 전부 20px 남짓으로 같다.
            // 사과 자리만 따로 띄우면 그 자리만 40px이 된다.
            //
            // 제목끼리도 붙여 놓는다 — macOS는 사이를 띄우지 않고 각 제목의
            // 좌우 여백(menuTitlePad)으로만 나눈다.
            Row {
                height: parent.height
                spacing: 0

                Repeater {
                    model: root.menus

                    delegate: Item {
                        id: titleItem

                        required property var modelData
                        required property int index

                        width: titleLabel.width + 2 * root.theme.menuTitlePad
                        height: root.theme.barHeight

                        Rectangle {
                            anchors.fill: parent
                            color: root.openIndex === titleItem.index
                                ? root.theme.menuHighlight : "transparent"
                        }

                        Text {
                            id: titleLabel
                            anchors.centerIn: parent
                            text: titleItem.modelData.label
                            color: root.theme.textPrimary
                            font.family: root.theme.fontFamily
                            font.pixelSize: root.theme.fontSize
                        }

                        MouseArea {
                            anchors.fill: parent

                            onClicked: root.toggleMenu(
                                titleItem.mapToItem(root.contentItem, 0, 0).x,
                                titleItem.index, false)
                        }
                    }
                }
            }
        }

        // 오른쪽: 상태 자리 + 시계.
        Row {
            anchors.right: parent.right
            anchors.rightMargin: root.theme.barPadding
            anchors.verticalCenter: parent.verticalCenter
            spacing: root.theme.barSpacing

            Repeater {
                model: ["◉", "▤", "◍"]

                delegate: Text {
                    required property string modelData
                    text: modelData
                    color: root.theme.textPrimary
                    font.family: root.theme.fontFamily
                    font.pixelSize: root.theme.fontSize
                }
            }

            Text {
                id: clock
                color: root.theme.textPrimary
                font.family: root.theme.fontFamily
                font.pixelSize: root.theme.fontSize

                // Mojave 실측: "Mon 7:16 PM" — 요일 약어 + 12시간제. 날짜는 없다.
                function refresh() {
                    clock.text = Qt.formatDateTime(new Date(), "ddd h:mm AP");
                }

                Component.onCompleted: refresh()

                Timer {
                    interval: 1000
                    running: true
                    repeat: true
                    onTriggered: clock.refresh()
                }
            }
        }
    }

    // 드롭다운. 표면 아래쪽에 자리를 미리 잡아 두었으므로 띠에 틈 없이 붙는다
    // (실측: 패널이 띠 바로 아래 y=22에서 시작한다).
    Item {
        id: dropdown

        visible: root.openIndex >= 0 || root.appleOpen
        // 제목의 파란 하이라이트보다 1px 왼쪽에서 시작한다. 실측: 하이라이트가
        // x=45..106일 때 패널의 검은 세로 선은 x=44에 있다 — **패널의 안쪽**이
        // 제목의 왼쪽 끝과 맞는다. 패널 테두리를 제목 끝에 맞추면 안쪽이 1px
        // 오른쪽으로 밀려 제목과 어긋나 보인다 (사용자 실측).
        x: root.openX - 1
        y: root.theme.barHeight
        width: root.theme.menuWidth
        height: root.dropdownHeight
        // menuMaxHeight보다 긴 메뉴는 잘려야 한다 — 안 그러면 바탕 밖으로 글자가
        // 흘러나와 바탕화면 위에 그려진다.
        clip: true

        // 바탕과 테두리. 위는 띠에 붙어 각지고 아래만 둥글며, 사방에 검은 1px
        // 선이 있다 (실측: 좌우 x=106·x=360, 위 y=21, 아래 y=527이 모두 0,0,0).
        //
        // 테두리는 1px 안쪽에 바탕을 깔아 만든다. Rectangle의 border 대신 이렇게
        // 하는 이유는 아래와 같다 — QML Rectangle은 네 모서리를 모두 둥글리므로
        // 위쪽에 남는 둥근 자리를 사각형으로 덮어야 하는데, border를 쓰면 그
        // 덮개가 테두리까지 지운다.
        Rectangle {
            anchors.fill: parent
            color: root.theme.menuBorder
            radius: root.theme.menuRadius
        }

        // 안쪽 모서리 반지름은 바깥보다 **1 작아야** 한다. 같은 값으로 두면 두
        // 원호가 같은 중심을 갖지 못해 아래 모서리에서 검은 띠가 45도 방향으로
        // 0.7px까지 얇아진다 — 1px 선이어야 할 자리가 뭉개진 회색으로 보인다
        // (사용자 실측). 1 작게 두면 두 원호가 같은 중심이라 어디서나 1px다.
        Rectangle {
            anchors.fill: parent
            anchors.margins: 1
            color: root.theme.menuSurface
            radius: root.theme.menuRadius - 1
        }

        // 위쪽 모서리를 각지게. 테두리 색으로 한 번 덮어 위 테두리를 곧게 펴고,
        // 바탕색으로 한 번 더 덮어 안쪽 둥근 자리를 채운다.
        Rectangle {
            anchors.top: parent.top
            anchors.left: parent.left
            anchors.right: parent.right
            height: root.theme.menuRadius
            color: root.theme.menuBorder
        }

        Rectangle {
            anchors.top: parent.top
            anchors.topMargin: 1
            anchors.left: parent.left
            anchors.leftMargin: 1
            anchors.right: parent.right
            anchors.rightMargin: 1
            height: root.theme.menuRadius
            color: root.theme.menuSurface
        }

        // 좌우로 1px 들여 놓는다 — 항목 배경과 구분선이 테두리를 덮지 않게.
        // 실측: 구분선은 x=107..359로 테두리(x=106, x=360) 안쪽에서 끝난다.
        Column {
            anchors.top: parent.top
            anchors.topMargin: root.theme.menuPadTop
            anchors.left: parent.left
            anchors.leftMargin: 1
            anchors.right: parent.right
            anchors.rightMargin: 1

            Repeater {
                model: root.openItems

                delegate: Item {
                    id: menuItem

                    required property var modelData

                    width: parent.width // 테두리 안쪽 폭 (Column이 1px 들여 놓았다)
                    height: menuItem.modelData.separator
                        ? root.theme.menuSeparatorHeight : root.theme.menuItemHeight

                    // 구분선은 패널 전체 폭이다 (실측) — 좌우로 들여쓰지 않는다.
                    Rectangle {
                        visible: menuItem.modelData.separator
                        anchors.verticalCenter: parent.verticalCenter
                        anchors.left: parent.left
                        anchors.right: parent.right
                        height: root.theme.menuSeparatorWidth
                        color: root.theme.separator
                    }

                    Rectangle {
                        anchors.fill: parent
                        visible: !menuItem.modelData.separator
                        color: itemMouse.containsMouse && menuItem.modelData.enabled
                            ? root.theme.menuHighlight : "transparent"
                    }

                    // 체크 표시. macOS는 항목 글자 왼쪽 여백에 그린다 — 우리도
                    // 글자가 menuPadLeft만큼 들여쓰여 있어 그 자리가 비어 있다.
                    // 라디오는 채운 점이다 (macOS와 같다).
                    Text {
                        visible: menuItem.modelData.checked === true
                        anchors.verticalCenter: parent.verticalCenter
                        anchors.left: parent.left
                        anchors.leftMargin: root.theme.menuPadLeft / 2
                        text: menuItem.modelData.radio ? "•" : "✓"
                        color: root.theme.textPrimary
                        font.family: root.theme.fontFamily
                        font.pixelSize: root.theme.fontSize
                    }

                    // 바로가기 열. 왼쪽 정렬이 아니라 **오른쪽 끝을 menuPadRight에
                    // 붙인다** — 실측: "⌘H"(Hide Finder)와 "⌥⌘H"(Hide Others)의
                    // 잉크 오른쪽 끝이 둘 다 x=214이고 패널 안쪽이 x=223이다.
                    // 그래서 이름이 길어도 바로가기는 제자리에 선다.
                    Text {
                        id: shortcutLabel

                        visible: !menuItem.modelData.separator
                            && (menuItem.modelData.shortcut || "").length > 0
                        anchors.verticalCenter: parent.verticalCenter
                        anchors.right: parent.right
                        anchors.rightMargin: root.theme.menuPadRight
                        text: menuItem.modelData.shortcut || ""
                        color: menuItem.modelData.enabled
                            ? root.theme.textPrimary : root.theme.menuDisabled
                        font.family: root.theme.fontFamily
                        font.pixelSize: root.theme.fontSize
                    }

                    Text {
                        anchors.verticalCenter: parent.verticalCenter
                        anchors.left: parent.left
                        anchors.leftMargin: root.theme.menuPadLeft
                        anchors.right: parent.right
                        // 바로가기가 있으면 그만큼 오른쪽을 비워 준다. 없으면
                        // (데스크톱 메뉴·앱 메뉴) 예전과 한 픽셀도 달라지지 않는다.
                        anchors.rightMargin: root.theme.menuPadRight
                            + (shortcutLabel.visible
                                ? shortcutLabel.width + root.theme.menuShortcutGap : 0)
                        visible: !menuItem.modelData.separator
                        text: menuItem.modelData.label
                        elide: Text.ElideRight
                        color: menuItem.modelData.enabled
                            ? root.theme.textPrimary : root.theme.menuDisabled
                        font.family: root.theme.fontFamily
                        font.pixelSize: root.theme.fontSize
                    }

                    MouseArea {
                        id: itemMouse
                        anchors.fill: parent
                        hoverEnabled: true

                        // 비활성 항목과 구분선도 클릭을 **삼킨다**. MouseArea를
                        // 꺼 두면 클릭이 아래 깔린 닫기용 MouseArea로 내려가
                        // 메뉴가 닫힌다 — macOS는 아무 일도 일어나지 않는다
                        // (사용자 실측: 비활성 항목을 누르면 팝업이 사라졌다).
                        onClicked: {
                            if (menuItem.modelData.separator
                                    || !menuItem.modelData.enabled) {
                                return;
                            }
                            root.activate(menuItem.modelData);
                        }
                    }
                }
            }
        }
    }
}
