pragma ComponentBehavior: Bound

// Pokidee 상단바 — macOS 메뉴바 자리.
//
// 왼쪽은 앱 이름/메뉴, 오른쪽은 상태 아이콘과 시계. 전부 커스텀 드로잉이며
// 지금은 자리만 잡아둔 placeholder다 (실제 메뉴/상태는 나중에 붙인다).
import QtQuick
import org.kde.layershell as LayerShell

Window {
    id: root

    // 화면 위쪽 전체 폭. 위/왼쪽/오른쪽을 모두 앵커해야 폭이 화면을 채운다.
    LayerShell.Window.anchors: LayerShell.Window.AnchorTop
        | LayerShell.Window.AnchorLeft
        | LayerShell.Window.AnchorRight
    LayerShell.Window.layer: LayerShell.Window.LayerTop
    LayerShell.Window.exclusionZone: root.barHeight // 창이 이 아래에 배치된다
    LayerShell.Window.keyboardInteractivity: LayerShell.Window.KeyboardInteractivityNone

    visible: true
    flags: Qt.FramelessWindowHint
    color: "transparent"

    readonly property int barHeight: 28
    height: barHeight

    Rectangle {
        anchors.fill: parent
        color: "#cc1c1c1e"

        // 아래쪽 1px 구분선.
        Rectangle {
            anchors {
                left: parent.left
                right: parent.right
                bottom: parent.bottom
            }
            height: 1
            color: "#33ffffff"
        }

        // 왼쪽: 앱 이름 + 메뉴 자리.
        Row {
            anchors.left: parent.left
            anchors.leftMargin: 14
            anchors.verticalCenter: parent.verticalCenter
            spacing: 18

            Text {
                text: "Pokidee"
                color: "#f2f2f7"
                font.pixelSize: 13
                font.bold: true
            }

            // 메뉴는 영어로 둔다. 테스트 VM엔 한글 폰트가 없어서 한글은 두부로 나온다.
            Repeater {
                model: ["File", "Edit", "View", "Window"]

                delegate: Text {
                    required property string modelData
                    text: modelData
                    color: "#d0d0d5"
                    font.pixelSize: 13
                }
            }
        }

        // 오른쪽: 상태 자리 + 시계.
        Row {
            anchors.right: parent.right
            anchors.rightMargin: 14
            anchors.verticalCenter: parent.verticalCenter
            spacing: 18

            Repeater {
                model: ["◉", "▤", "◍"]

                delegate: Text {
                    required property string modelData
                    text: modelData
                    color: "#d0d0d5"
                    font.pixelSize: 13
                }
            }

            Text {
                id: clock
                color: "#f2f2f7"
                font.pixelSize: 13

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
