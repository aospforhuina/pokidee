pragma ComponentBehavior: Bound

// Pokidee 상단바 — macOS 메뉴바 자리.
//
// 왼쪽은 앱 이름과 **앞에 있는 창의 실제 메뉴**, 오른쪽은 상태 아이콘과 시계.
// 메뉴는 컴포지터가 "지금 앞에 있는 창의 메뉴가 어디 있는지"를 밀어주면
// appMenu가 D-Bus로 읽어 온 것이다 (main.cpp의 AppMenu). 전부 커스텀 드로잉이다.
//
// 표면 높이: 컴포지터는 layer surface를 첫 commit에서만 configure하므로
// (pokidee.c의 layer_surface_handle_commit) 메뉴가 열릴 때 표면을 늘릴 방법이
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

    readonly property var menus: appMenu.menus

    // 지금 열려 있는 최상위 메뉴. -1이면 닫힘.
    property int openIndex: -1
    // 열린 메뉴의 가로 위치(창 기준). 누를 때 한 번 계산해 둔다 — Repeater의
    // delegate는 밖에서 가리킬 수 없어서 열려 있는 동안만 유효한 값을 들고 있다.
    property real openX: 0

    // 지금 열려 있는 메뉴의 항목들. visible이 false인 것은 앱이 숨기라고 한 것이다.
    readonly property var openItems: {
        if (root.openIndex < 0 || root.openIndex >= root.menus.length) {
            return [];
        }
        return root.menus[root.openIndex].children.filter(function (item) {
            return item.visible;
        });
    }

    readonly property int dropdownHeight: Math.min(
        root.theme.menuMaxHeight,
        root.openItems.length * root.theme.menuItemHeight + 2 * root.theme.menuPadV)

    // 입력 영역 (main.cpp의 WindowMask). 닫혀 있으면 띠만, 열려 있으면 표면 전체 —
    // 메뉴 밖을 누르면 닫히는 게 macOS 동작이라 그 클릭도 우리가 받아야 한다.
    function updateMask() {
        var masked = root.openIndex >= 0 ? root.height : root.theme.barHeight;
        windowMask.setRects(root, [Qt.rect(0, 0, root.width, masked)]);
    }

    Component.onCompleted: root.updateMask()
    onOpenIndexChanged: root.updateMask()

    // 앱이 바뀌면 열려 있던 메뉴는 남의 것이다.
    Connections {
        target: appMenu

        function onMenuChanged() {
            root.openIndex = -1;
        }
    }

    // 메뉴가 열려 있을 때 그 밖을 누르면 닫는다. 띠와 드롭다운보다 아래에 깔린다.
    MouseArea {
        anchors.fill: parent
        enabled: root.openIndex >= 0
        onClicked: root.openIndex = -1
    }

    Rectangle {
        id: bar

        anchors.top: parent.top
        anchors.left: parent.left
        anchors.right: parent.right
        height: root.theme.barHeight
        color: root.theme.barSurface

        // 왼쪽: 앱 이름 + 메뉴 제목.
        Row {
            anchors.left: parent.left
            anchors.leftMargin: root.theme.barPadding
            anchors.top: parent.top
            height: parent.height
            spacing: 0

            Text {
                text: "Pokidee"
                height: parent.height
                verticalAlignment: Text.AlignVCenter
                color: root.theme.textPrimary
                font.family: root.theme.fontFamily
                font.pixelSize: root.theme.fontSize
                font.bold: true
            }

            Item {
                width: root.theme.barSpacing
                height: 1
            }

            // 제목끼리는 붙여 놓는다 — macOS는 사이를 띄우지 않고 각 제목의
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

                            onClicked: {
                                if (root.openIndex === titleItem.index) {
                                    root.openIndex = -1;
                                    return;
                                }
                                root.openX = titleItem.mapToItem(root.contentItem, 0, 0).x;
                                root.openIndex = titleItem.index;
                            }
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

                function refresh() {
                    clock.text = Qt.formatDateTime(new Date(), "MMM d HH:mm");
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

    // 드롭다운. 표면 아래쪽에 자리를 미리 잡아 두었으므로 띠 바로 밑에 그린다.
    Rectangle {
        id: dropdown

        visible: root.openIndex >= 0
        x: root.openX
        y: root.theme.barHeight
        width: root.theme.menuWidth
        height: root.dropdownHeight
        color: root.theme.menuSurface
        radius: root.theme.menuRadius

        Column {
            anchors.top: parent.top
            anchors.topMargin: root.theme.menuPadV
            anchors.left: parent.left
            anchors.right: parent.right

            Repeater {
                model: root.openItems

                delegate: Item {
                    id: menuItem

                    required property var modelData

                    width: dropdown.width
                    height: root.theme.menuItemHeight

                    // 구분선도 항목 하나만큼 자리를 차지한다 (macOS와 같다).
                    Rectangle {
                        visible: menuItem.modelData.separator
                        anchors.verticalCenter: parent.verticalCenter
                        anchors.left: parent.left
                        anchors.leftMargin: root.theme.menuPadH
                        anchors.right: parent.right
                        anchors.rightMargin: root.theme.menuPadH
                        height: 1
                        color: root.theme.separator
                    }

                    Rectangle {
                        anchors.fill: parent
                        visible: !menuItem.modelData.separator
                        color: itemMouse.containsMouse && menuItem.modelData.enabled
                            ? root.theme.menuHighlight : "transparent"
                    }

                    Text {
                        anchors.verticalCenter: parent.verticalCenter
                        anchors.left: parent.left
                        anchors.leftMargin: root.theme.menuPadH
                        anchors.right: parent.right
                        anchors.rightMargin: root.theme.menuPadH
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
                        enabled: !menuItem.modelData.separator && menuItem.modelData.enabled

                        onClicked: {
                            appMenu.click(menuItem.modelData.id);
                            root.openIndex = -1;
                        }
                    }
                }
            }
        }
    }
}
