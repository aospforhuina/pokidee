pragma ComponentBehavior: Bound

// Pokidee dock — a floating, fully custom-drawn dock.
//
// Everything here is drawn from primitives (Rectangle/Row/Text): no Qt Quick
// Controls, so the look is entirely ours. C++ only supplies what QML cannot do:
// launching apps (`launcher.launch`) and the window list (`windows`).
//
// Left of the separator are launchers, right of it are minimized windows — the
// only way to bring a window back with the mouse, since there is no taskbar.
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
    readonly property int separatorWidth: 1
    // Everything from the screen's bottom edge up to the bar's top edge,
    // including the transparent inset below the bar.
    readonly property int reservedHeight: iconSize + 2 * pad + bottomInset

    readonly property int minimizedCount: windows.count
    readonly property int launcherWidth:
        apps.count * iconSize + Math.max(0, apps.count - 1) * gap
    // Separator + one gap on each side + the tiles themselves.
    readonly property int minimizedWidth: minimizedCount > 0
        ? gap + separatorWidth + gap
          + minimizedCount * iconSize + (minimizedCount - 1) * gap
        : 0

    // What each icon launches. Edit freely.
    ListModel {
        id: apps
        ListElement { name: "Terminal"; command: "foot" }
        ListElement { name: "Launcher"; command: "fuzzel" }
        ListElement { name: "Editor"; command: "foot -e nano" }
        ListElement { name: "Firefox"; command: "firefox" }
    }

    width: 2 * pad + launcherWidth + minimizedWidth
    height: reservedHeight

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

            // Minimized windows. Invisible (and so not laid out at all) when
            // there are none, which is what keeps the plain dock unchanged.
            Item {
                id: minimizedGroup
                visible: root.minimizedCount > 0
                width: separator.width + root.gap + tiles.width
                height: root.iconSize

                Rectangle {
                    id: separator
                    anchors.verticalCenter: parent.verticalCenter
                    width: root.separatorWidth
                    height: root.iconSize * 0.55
                    color: "#33ffffff"
                }

                Row {
                    id: tiles
                    anchors.verticalCenter: parent.verticalCenter
                    x: separator.width + root.gap
                    spacing: root.gap

                    Repeater {
                        model: windows

                        delegate: Rectangle {
                            id: tile
                            required property int index
                            required property string appId
                            required property string title

                            width: root.iconSize
                            height: root.iconSize
                            radius: 12
                            color: tileTap.pressed ? "#4a4a4c"
                                 : tileHover.hovered ? "#3a3a3c" : "#2c2c2e"
                            scale: tileTap.pressed ? 0.92 : 1.0

                            Behavior on color {
                                ColorAnimation { duration: 120 }
                            }
                            Behavior on scale {
                                NumberAnimation { duration: 90 }
                            }

                            HoverHandler { id: tileHover }

                            TapHandler {
                                id: tileTap
                                // Restores and focuses; the compositor then
                                // reports it unminimized and the tile goes away.
                                onTapped: windows.activate(tile.index)
                            }

                            Text {
                                anchors.centerIn: parent
                                text: tile.appId.charAt(0)
                                color: "#f2f2f7"
                                font.pixelSize: 20
                            }
                        }
                    }
                }
            }
        }
    }
}
