pragma ComponentBehavior: Bound

// Pokidee dock — a floating, fully custom-drawn dock.
//
// Everything here is drawn from primitives (Rectangle/Row/Text): no Qt Quick
// Controls, so the look is entirely ours. C++ only supplies what QML cannot do:
// launching apps (`launcher.launch`) and the window list (`windows`).
//
// Launchers sit on one row. An app that has a window gets a small dot under its
// icon, like macOS: click it to bring that window back (or forward, if it is
// already visible), or to launch the app when it has no window at all.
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

    // 독이 차지하는 높이. 위아래 여백이 같고, 아래는 화면 바닥에 바로 붙는다
    // (Mojave 실측: 독 바닥과 화면 바닥 사이에 틈이 없다).
    readonly property int reservedHeight: root.theme.iconSize + 2 * root.theme.dockPad

    readonly property int launcherWidth:
        apps.count * root.theme.iconSize
        + Math.max(0, apps.count - 1) * root.theme.dockGap

    // What each icon launches, and which window belongs to it. appId is the key
    // into the shell's window list (main.cpp). The editor runs kate rather than
    // "foot -e nano" so it has its own appId: a terminal-only editor shares
    // foot's appId and both icons light up for one window. iconName is a
    // freedesktop icon-theme name, resolved by the shell's IconProvider; leave it
    // empty when no icon exists (fuzzel ships none) and the icon shows the app's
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

    // 독 바탕. 아래 모서리는 화면 밖으로 밀어 잘리게 한다 — Mojave 독은 위 모서리만
    // 둥글고 아래는 각진 채 화면 바닥에 붙기 때문이다 (실측).
    Rectangle {
        id: slab
        anchors.fill: parent
        anchors.bottomMargin: -root.theme.dockRadius
        radius: root.theme.dockRadius
        color: root.theme.dockSurface

        // 위 모서리 1px 하이라이트. 둥근 구간은 비워 둔다 — 직선으로 그으면
        // 곡선 밖으로 삐져나온다.
        Rectangle {
            anchors {
                top: parent.top
                left: parent.left
                right: parent.right
                leftMargin: root.theme.dockRadius
                rightMargin: root.theme.dockRadius
            }
            height: 1
            color: root.theme.dockTopEdge
        }
    }

    Row {
        anchors.horizontalCenter: parent.horizontalCenter
        anchors.top: parent.top
        anchors.topMargin: root.theme.dockPad
        spacing: root.theme.dockGap

        Repeater {
            model: apps

            // 아이콘 한 칸. 칸 높이가 아이콘보다 dockPad만큼 길어서, 점이 아이콘
            // 아래 여백에 놓인다 (Mojave 실측: 점은 독 바닥에서 3px 위).
            delegate: Item {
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
                height: root.theme.iconSize + root.theme.dockPad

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
                // — a missing icon must not leave a blank slot. macOS icons fill
                // the slot: there is no tile behind them.
                Image {
                    id: appIcon
                    anchors.horizontalCenter: parent.horizontalCenter
                    anchors.top: parent.top
                    source: icon.iconName.length > 0
                        ? "image://icon/" + icon.iconName : ""
                    sourceSize.width: root.theme.iconSize
                    sourceSize.height: root.theme.iconSize
                    // 크기를 명시한다 — sourceSize만 두면 아이콘이 없을 때
                    // (source가 빈 문자열) 크기가 0이라 폴백 글자가 붙을 자리가 없다.
                    width: root.theme.iconSize
                    height: root.theme.iconSize
                    smooth: true
                }

                Text {
                    anchors.centerIn: appIcon
                    visible: appIcon.status !== Image.Ready
                    text: icon.name.charAt(0)
                    color: root.theme.textPrimary
                    font.pixelSize: root.theme.fontSizeIcon
                }

                // The macOS running indicator: a small dot, not a bar.
                Rectangle {
                    anchors.horizontalCenter: parent.horizontalCenter
                    anchors.bottom: parent.bottom
                    anchors.bottomMargin: root.theme.dotMargin
                    width: root.theme.dotSize
                    height: root.theme.dotSize
                    radius: root.theme.dotSize / 2
                    color: root.theme.dot
                    visible: icon.running
                }
            }
        }
    }
}
