pragma ComponentBehavior: Bound

// Pokidee dock — a floating, fully custom-drawn dock.
//
// Everything here is drawn from primitives (Rectangle/Column/Row/Text): no Qt
// Quick Controls, so the look is entirely ours. C++ only supplies what QML
// cannot do: launching apps (`launcher.launch`).
//
// Launchers sit on the top row. The row under the divider is a placeholder for
// the window list, which the shell already receives but does not draw yet.
import QtQuick
import org.kde.layershell as LayerShell

Window {
    id: root

    // Attach this window to the compositor as a bottom layer surface.
    LayerShell.Window.anchors: LayerShell.Window.AnchorBottom
    LayerShell.Window.layer: LayerShell.Window.LayerTop
    // Reserve our height so maximized windows stop above us. Without this the
    // compositor leaves the whole bottom edge usable and a maximized window
    // runs underneath the dock. The top bar does the same on its side.
    LayerShell.Window.exclusionZone: root.reservedHeight
    LayerShell.Window.keyboardInteractivity: LayerShell.Window.KeyboardInteractivityNone

    visible: true
    flags: Qt.FramelessWindowHint
    color: "transparent"

    readonly property int iconSize: 48
    readonly property int gap: 10
    readonly property int pad: 10
    readonly property int bottomInset: 8 // visual gap under the dock
    readonly property int rowGap: 6 // launcher row ↔ divider ↔ window row
    readonly property int dividerHeight: 1
    readonly property int windowRowHeight: 16
    // Everything from the screen's bottom edge up to the bar's top edge,
    // including the transparent inset below the bar.
    readonly property int reservedHeight: iconSize + 2 * pad + bottomInset
        + 2 * rowGap + dividerHeight + windowRowHeight

    readonly property int launcherWidth:
        apps.count * iconSize + Math.max(0, apps.count - 1) * gap

    // What each icon launches. Edit freely.
    ListModel {
        id: apps
        ListElement { name: "Terminal"; command: "foot" }
        ListElement { name: "Launcher"; command: "fuzzel" }
        ListElement { name: "Editor"; command: "foot -e nano" }
        ListElement { name: "Firefox"; command: "firefox" }
    }

    width: 2 * pad + launcherWidth
    height: reservedHeight

    Rectangle {
        anchors.fill: parent
        anchors.bottomMargin: root.bottomInset
        radius: 18
        color: "#cc1c1c1e"
        border.color: "#33ffffff"
        border.width: 1

        Row {
            id: launchers
            anchors.horizontalCenter: parent.horizontalCenter
            anchors.top: parent.top
            anchors.topMargin: root.pad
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

        Rectangle {
            id: divider
            anchors.horizontalCenter: parent.horizontalCenter
            anchors.top: launchers.bottom
            anchors.topMargin: root.rowGap
            width: root.launcherWidth
            height: root.dividerHeight
            color: "#33ffffff"
        }

        // Placeholder for the window list — the shell already tracks windows
        // (`windows` in main.cpp), drawing them here is the next step.
        Text {
            anchors.horizontalCenter: parent.horizontalCenter
            anchors.top: divider.bottom
            anchors.topMargin: root.rowGap
            width: root.launcherWidth
            height: root.windowRowHeight
            text: "여러창"
            color: "#8e8e93"
            font.pixelSize: 12
            horizontalAlignment: Text.AlignHCenter
            verticalAlignment: Text.AlignVCenter
        }
    }
}
