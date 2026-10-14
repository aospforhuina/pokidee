pragma ComponentBehavior: Bound

// Pokidee dock — a floating, fully custom-drawn dock.
//
// Everything here is drawn from primitives (Rectangle/Row/Text): no Qt Quick
// Controls, so the look is entirely ours. C++ only supplies what QML cannot do:
// launching apps (`launcher.launch`) and the window list (`windows`).
//
// Launchers sit on one row. An app that has a window gets a short underline under
// its icon, like a taskbar: click it to bring that window back (or forward, if it
// is already visible), or to launch the app when it has no window at all.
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
    // Everything from the screen's bottom edge up to the bar's top edge,
    // including the transparent inset below the bar.
    readonly property int reservedHeight: iconSize + 2 * pad + bottomInset

    readonly property int launcherWidth:
        apps.count * iconSize + Math.max(0, apps.count - 1) * gap

    // What each icon launches, and which window belongs to it. appId is the key
    // into the shell's window list (main.cpp). Note the two foot entries share
    // one appId: a foot window underlines Terminal and Editor both.
    ListModel {
        id: apps
        ListElement { name: "Terminal"; command: "foot"; appId: "foot" }
        ListElement { name: "Launcher"; command: "fuzzel"; appId: "fuzzel" }
        ListElement { name: "Editor"; command: "foot -e nano"; appId: "foot" }
        ListElement { name: "Firefox"; command: "firefox"; appId: "firefox" }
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
            anchors.centerIn: parent
            spacing: root.gap

            Repeater {
                model: apps

                delegate: Rectangle {
                    id: icon
                    required property int index
                    required property string name
                    required property string command
                    required property string appId

                    // A window of this app exists (visible or minimized alike).
                    readonly property bool running:
                        windows.runningApps.indexOf(icon.appId) >= 0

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
                        // Bring this app's window forward — the compositor also
                        // restores it if it was minimized. Only launch when the
                        // app has no window at all.
                        onTapped: {
                            if (!windows.activateApp(icon.appId)) {
                                launcher.launch(icon.command)
                            }
                        }
                    }

                    Text {
                        anchors.centerIn: parent
                        text: icon.name.charAt(0)
                        color: "#f2f2f7"
                        font.pixelSize: 20
                    }

                    // The taskbar-style underline for a running app.
                    Rectangle {
                        anchors.horizontalCenter: parent.horizontalCenter
                        anchors.bottom: parent.bottom
                        anchors.bottomMargin: 4
                        width: 16
                        height: 3
                        radius: 1.5
                        color: "#f2f2f7"
                        visible: icon.running
                    }
                }
            }
        }
    }
}
