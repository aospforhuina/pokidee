// "Perennis 정보" 패널 — macOS  메뉴의 "이 Mac에 관하여" 자리.
//
// 창 관리가 없으므로 컴포지터가 창을 띄워줄 수 없다. 대신 화면 전체를 덮는
// overlay layer surface 하나를 띄우고 가운데에 상자를 그린다: 창 없이도 "잠깐
// 앞에 무언가 뜨는" 동작이 되고, 아무 데나 누르면 닫힌다.
//
// 처음에는 visible: false다. 숨은 채로 두는 게 안전한 이유: 컴포지터는 layer
// surface를 **첫 commit에서만** configure하므로(perennis.c의
// layer_surface_handle_commit) 처음부터 보이게 두면 화면을 늘 덮고 있게 된다.
// Qt는 visible이 되는 순간에야 layer surface를 만들고 첫 commit을 하므로,
// 나중에 켜도 그때 크기가 잡힌다.
import QtQuick
import org.kde.layershell as LayerShell

Window {
    id: root

    required property QtObject theme

    LayerShell.Window.layer: LayerShell.Window.LayerOverlay
    LayerShell.Window.anchors: LayerShell.Window.AnchorTop
        | LayerShell.Window.AnchorBottom
        | LayerShell.Window.AnchorLeft
        | LayerShell.Window.AnchorRight
    LayerShell.Window.keyboardInteractivity: LayerShell.Window.KeyboardInteractivityNone

    visible: false
    flags: Qt.FramelessWindowHint
    color: "transparent"

    function open() {
        root.visible = true;
    }

    // 밖을 누르면 닫힌다. macOS의 정보 창과 달리 닫기 버튼을 만들지 않았다 —
    // 누를 곳이 하나뿐이면 어디를 눌러도 된다는 걸 금방 배운다.
    MouseArea {
        anchors.fill: parent
        onClicked: root.visible = false
    }

    Rectangle {
        id: panel

        anchors.centerIn: parent
        width: 360
        // 마땅한 Theme 토큰이 없어 독 여백을 빌려 쓴다 — 값을 여기에 하나 더
        // 적으면 테마를 고칠 때 이 상자만 따로 논다.
        readonly property int padV: root.theme.dockPad * 2

        height: info.implicitHeight + 2 * panel.padV
        radius: root.theme.menuRadius
        color: root.theme.menuSurface
        border.width: 1
        border.color: root.theme.separator

        Column {
            id: info

            anchors.centerIn: parent
            spacing: 6

            Text {
                anchors.horizontalCenter: parent.horizontalCenter
                text: "Perennis"
                color: root.theme.textPrimary
                font.family: root.theme.fontFamily
                font.pixelSize: root.theme.fontSizeIcon
                font.bold: true
            }

            Text {
                anchors.horizontalCenter: parent.horizontalCenter
                text: "A wlroots Wayland compositor with a Qt6 QML shell"
                color: root.theme.textPrimary
                font.family: root.theme.fontFamily
                font.pixelSize: root.theme.fontSize
            }

            Text {
                anchors.horizontalCenter: parent.horizontalCenter
                text: "A macOS Mojave look-alike, in progress"
                color: root.theme.menuDisabled
                font.family: root.theme.fontFamily
                font.pixelSize: root.theme.fontSize
            }
        }
    }
}
