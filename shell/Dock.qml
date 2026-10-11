pragma ComponentBehavior: Bound

// Pokidee dock — a floating, fully custom-drawn dock.
//
// Everything here is drawn from primitives (Rectangle/Row/Text): no Qt Quick
// Controls, so the look is entirely ours. Only launching apps is delegated to
// the C++ side (`launcher.launch`).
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
    readonly property int gap: 10
    readonly property int pad: 10
    readonly property int bottomInset: 8 // visual gap under the dock

    // What each icon launches. Edit freely.
    ListModel {
        id: apps
        ListElement { name: "Terminal"; command: "foot" }
        ListElement { name: "Launcher"; command: "fuzzel" }
        ListElement { name: "Editor"; command: "foot -e nano" }
        ListElement { name: "Firefox"; command: "firefox" }
    }

    width: apps.count * iconSize + (apps.count - 1) * gap + 2 * pad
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
                model: apps

                delegate: Rectangle {
                    id: icon
                    required property int index
                    required property string name
                    required property string command

                    width: root.iconSize
                    height: root.iconSize
                    radius: 12
                    color: tap.pressed ? "#4a4a4c"
                         : hovered.hovered ? "#3a3a3c" : "#2c2c2e"
                    scale: tap.pressed ? 0.92 : 1.0

                    Behavior on color {
                        ColorAnimation { duration: 120 }
                    }
                    Behavior on scale {
                        NumberAnimation { duration: 90 }
                    }

                    HoverHandler { id: hovered }

                    TapHandler {
                        id: tap
                        onTapped: launcher.launch(icon.command)
                    }

                    Text {
                        anchors.centerIn: parent
                        text: icon.name.charAt(0)
                        color: "#f2f2f7"
                        font.pixelSize: 20
                    }
                }
            }
        }
    }
}
