pragma ComponentBehavior: Bound

// Pokidee dock — a floating, fully custom-drawn dock.
//
// Everything here is drawn from primitives (Rectangle/Row/Text): no Qt Quick
// Controls, so the look is entirely ours. Icons are placeholders for now;
// launching and magnification come later.
import QtQuick
import org.kde.layershell as LayerShell

Window {
    id: root

    // Attach this window to the compositor as a bottom layer surface.
    LayerShell.Window.anchors: LayerShell.Window.AnchorBottom
    LayerShell.Window.layer: LayerShell.Window.LayerTop
    LayerShell.Window.exclusionZone: 0 // float over windows, reserve no space
    LayerShell.Window.keyboardInteractivity: LayerShell.Window.KeyboardInteractivityNone

    visible: true
    flags: Qt.FramelessWindowHint
    color: "transparent"

    readonly property int iconSize: 48
    readonly property int iconCount: 6
    readonly property int gap: 10
    readonly property int pad: 10
    readonly property int bottomInset: 8 // visual gap under the dock

    width: iconCount * iconSize + (iconCount - 1) * gap + 2 * pad
    height: iconSize + 2 * pad + bottomInset

    Rectangle {
        anchors.fill: parent
        anchors.bottomMargin: root.bottomInset
        radius: 18
        color: "#cc1c1c1e"
        border.color: "#33ffffff"
        border.width: 1

        Row {
            anchors.centerIn: parent
            spacing: root.gap

            Repeater {
                model: root.iconCount

                delegate: Rectangle {
                    id: icon
                    required property int index

                    width: root.iconSize
                    height: root.iconSize
                    radius: 12
                    color: hovered.hovered ? "#3a3a3c" : "#2c2c2e"

                    Behavior on color {
                        ColorAnimation { duration: 120 }
                    }

                    HoverHandler { id: hovered }

                    Text {
                        anchors.centerIn: parent
                        text: icon.index + 1
                        color: "#f2f2f7"
                        font.pixelSize: 18
                    }
                }
            }
        }
    }
}
