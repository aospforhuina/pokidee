pragma ComponentBehavior: Bound

// Pokidee 상단바 — macOS 메뉴바 자리.
//
// 왼쪽은 앱 이름/메뉴, 오른쪽은 상태 아이콘과 시계. 전부 커스텀 드로잉이며
// 지금은 자리만 잡아둔 placeholder다 (실제 메뉴/상태는 나중에 붙인다).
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

    height: root.theme.barHeight

    Rectangle {
        anchors.fill: parent
        color: root.theme.surface

        // 아래쪽 1px 구분선.
        Rectangle {
            anchors {
                left: parent.left
                right: parent.right
                bottom: parent.bottom
            }
            height: 1
            color: root.theme.surfaceBorder
        }

        // 왼쪽: 앱 이름 + 메뉴 자리.
        Row {
            anchors.left: parent.left
            anchors.leftMargin: root.theme.barPadding
            anchors.verticalCenter: parent.verticalCenter
            spacing: root.theme.barSpacing

            Text {
                text: "Pokidee"
                color: root.theme.textPrimary
                font.pixelSize: root.theme.fontSize
                font.bold: true
            }

            // 메뉴는 영어로 둔다. macOS 메뉴바가 영어인 것도 있지만, 무엇보다
            // 지금은 자리표시라 실제 메뉴 항목을 붙일 때 다시 정한다.
            Repeater {
                model: ["File", "Edit", "View", "Window"]

                delegate: Text {
                    required property string modelData
                    text: modelData
                    color: root.theme.textSecondary
                    font.pixelSize: root.theme.fontSize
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
                    color: root.theme.textSecondary
                    font.pixelSize: root.theme.fontSize
                }
            }

            Text {
                id: clock
                color: root.theme.textPrimary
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
}
