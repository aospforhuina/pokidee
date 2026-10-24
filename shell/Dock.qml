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
//
// 색·크기는 Theme에 있다 (main.qml이 초기 프로퍼티로 주입).
import QtQuick
import org.kde.layershell as LayerShell

Window {
    id: root

    required property QtObject theme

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

    // Everything from the screen's bottom edge up to the bar's top edge,
    // including the transparent inset below the bar.
    readonly property int reservedHeight:
        root.theme.iconSize + 2 * root.theme.dockPad + root.theme.dockBottomInset

    readonly property int launcherWidth:
        apps.count * root.theme.iconSize
        + Math.max(0, apps.count - 1) * root.theme.dockGap

    // What each icon launches, and which window belongs to it. appId is the key
    // into the shell's window list (main.cpp). The editor runs kate rather than
    // "foot -e nano" so it has its own appId: a terminal-only editor shares
    // foot's appId and both tiles light up for one window. iconName is a
    // freedesktop icon-theme name, resolved by the shell's IconProvider; leave it
    // empty when no icon exists (fuzzel ships none) and the tile shows the app's
    // first letter instead.
    ListModel {
        id: apps
        ListElement { name: "Terminal"; command: "foot"; appId: "foot"; iconName: "foot" }
        ListElement { name: "Launcher"; command: "fuzzel"; appId: "fuzzel"; iconName: "" }
        ListElement { name: "Editor"; command: "kate"; appId: "org.kde.kate"; iconName: "kate" }
        ListElement { name: "Firefox"; command: "firefox"; appId: "firefox"; iconName: "firefox" }
    }

    width: 2 * root.theme.dockPad + launcherWidth
    height: reservedHeight

    Rectangle {
        anchors.fill: parent
        anchors.bottomMargin: root.theme.dockBottomInset
        radius: root.theme.dockRadius
        color: root.theme.surface
        border.color: root.theme.surfaceBorder
        border.width: 1

        Row {
            anchors.centerIn: parent
            spacing: root.theme.dockGap

            Repeater {
                model: apps

                delegate: Rectangle {
                    id: icon
                    required property int index
                    required property string name
                    required property string command
                    required property string appId
                    required property string iconName

                    // A window of this app exists (visible or minimized alike).
                    readonly property bool running:
                        windows.runningApps.indexOf(icon.appId) >= 0

                    width: root.theme.iconSize
                    height: root.theme.iconSize
                    radius: root.theme.tileRadius
                    color: tap.pressed ? root.theme.tilePressed
                         : hovered.hovered ? root.theme.tileHover : root.theme.tile
                    scale: tap.pressed ? root.theme.tilePressScale : 1.0

                    Behavior on color {
                        ColorAnimation { duration: root.theme.durationColor }
                    }
                    Behavior on scale {
                        NumberAnimation { duration: root.theme.durationScale }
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

                    // The app's own icon when the theme has one (the shell's
                    // IconProvider resolves the name), otherwise its first letter
                    // — a missing icon must not leave an empty tile.
                    Image {
                        id: appIcon
                        anchors.centerIn: parent
                        source: icon.iconName.length > 0
                            ? "image://icon/" + icon.iconName : ""
                        sourceSize.width: root.theme.iconRequestSize
                        sourceSize.height: root.theme.iconRequestSize
                        smooth: true
                    }

                    Text {
                        anchors.centerIn: parent
                        visible: appIcon.status !== Image.Ready
                        text: icon.name.charAt(0)
                        color: root.theme.textPrimary
                        font.pixelSize: root.theme.fontSizeIcon
                    }

                    // The taskbar-style underline for a running app.
                    Rectangle {
                        anchors.horizontalCenter: parent.horizontalCenter
                        anchors.bottom: parent.bottom
                        anchors.bottomMargin: root.theme.underlineMargin
                        width: root.theme.underlineWidth
                        height: root.theme.underlineHeight
                        radius: root.theme.underlineRadius
                        color: root.theme.textPrimary
                        visible: icon.running
                    }
                }
            }
        }
    }
}
