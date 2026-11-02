pragma ComponentBehavior: Bound

// Pokidee dock — a floating, fully custom-drawn dock.
//
// Everything here is drawn from primitives (Rectangle/Row/Text): no Qt Quick
// Controls, so the look is entirely ours. C++ only supplies what QML cannot do:
// launching apps (`launcher.launch`) and the window list (`windows`).
//
// Launchers sit on one row. An app that has a window gets a small dot under its
// icon, like macOS: click it to bring that window back (or forward, if it is
// already visible), or to launch the app when it has no window at all. Hovering
// an icon shows the app's name in a bubble above the dock.
//
// The bubble needs room above the dock, so the surface is taller than the dock
// itself. Everything above the dock is `mask`ed out of the input region — a
// layer surface takes input over its whole rectangle, so without that the strip
// above the dock would swallow clicks meant for windows underneath.
//
// 색·크기는 Theme에 있다 (main.qml이 초기 프로퍼티로 주입).
import QtQuick
import org.kde.layershell as LayerShell

Window {
    id: root

    required property QtObject theme
    // What each icon launches, and which window belongs to it (Apps.qml) — the
    // desktop menu shows the same apps, so the list is not written down twice.
    required property QtObject apps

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

    // 라벨 띠를 입력 영역에서 뺀다 — 표면은 거기까지 그리지만 입력은 독 부분만
    // 받는다. QML에는 QRegion이 없어서 창을 C++로 넘긴다 (main.cpp의 WindowMask).
    Component.onCompleted: windowMask.setRects(root,
        [Qt.rect(0, root.labelArea, root.width, root.reservedHeight)])

    // 독이 차지하는 높이. 위아래 여백이 같고, 아래는 화면 바닥에 바로 붙는다
    // (Mojave 실측: 독 바닥과 화면 바닥 사이에 틈이 없다).
    readonly property int reservedHeight: root.theme.iconSize + 2 * root.theme.dockPad

    // 독 위에 라벨이 뜨는 만큼의 높이. 표면은 [라벨 영역][독] 두 칸이다.
    readonly property int labelArea: root.theme.labelGap + root.theme.labelHeight

    // 화면에서 표면이 차지하는 전체 높이. 창 배치에 쓰는 exclusionZone은 독
    // 높이(reservedHeight)뿐이다 — 라벨 영역까지 비우면 창이 33px 더 뜬다.
    readonly property int surfaceHeight: labelArea + reservedHeight

    readonly property int launcherWidth:
        apps.launchable.length * root.theme.iconSize
        + Math.max(0, apps.launchable.length - 1) * root.theme.dockGap

    width: 2 * root.theme.dockPad + launcherWidth
    height: surfaceHeight

    // 독 바탕. 아래 모서리는 화면 밖으로 밀어 잘리게 한다 — Mojave 독은 위 모서리만
    // 둥글고 아래는 각진 채 화면 바닥에 붙기 때문이다 (실측).
    //
    // 하이라이트는 테두리로 그린다. 위 선과 좌우 세로 선을 따로 그렸더니 둥근
    // 구간이 비어 띠가 끊겨 보였다 — 레퍼런스를 다시 재 보면 그 구간도 밝다
    // (실측: 좌상단 모서리 x 330..332가 y 1000에서 40 84 ac, y 1001에서 6b 8f 42.
    // 안티에일리어싱된 원호다). Rectangle의 테두리는 둥근 모서리를 따라 그려지므로
    // 한 번에 이어진다. 아래 모서리는 화면 밖이라 보이지 않는다.
    Rectangle {
        id: slab
        anchors.fill: parent
        anchors.topMargin: root.labelArea
        anchors.bottomMargin: -root.theme.dockRadius
        radius: root.theme.dockRadius
        color: root.theme.dockSurface
        border.width: 1
        border.color: root.theme.dockTopEdge
    }

    // 화면 바닥에 붙인다 — 위쪽 라벨 영역의 높이가 바뀌어도 아이콘 위치가
    // 흔들리지 않는다.
    Row {
        anchors.horizontalCenter: parent.horizontalCenter
        anchors.bottom: parent.bottom
        spacing: root.theme.dockGap

        Repeater {
            model: apps.launchable

            // 아이콘 한 칸. 칸 높이가 아이콘보다 dockPad만큼 길어서, 점이 아이콘
            // 아래 여백에 놓인다 (Mojave 실측: 점은 독 바닥에서 3px 위).
            delegate: Item {
                id: icon
                required property int index
                required property var modelData

                // modelData는 Apps.qml의 한 줄이다. 이름을 그대로 쓰면 아래
                // 참조들이 그대로 살아 있으므로 지역 이름으로만 꺼낸다.
                readonly property string name: modelData.name
                readonly property string command: modelData.command
                readonly property string appId: modelData.appId
                readonly property string iconName: modelData.iconName

                // A window of this app exists (visible or minimized alike).
                readonly property bool running:
                    windows.runningApps.indexOf(icon.appId) >= 0

                width: root.theme.iconSize
                height: root.theme.iconSize + root.theme.dockPad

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
                    font.family: root.theme.fontFamily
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

                // The app's name, floating above the dock while the pointer is on
                // the icon. Anchored to the icon's top edge, so the gap is
                // measured from the dock's top edge and has to step over the
                // icon's own top padding (dockPad) as well.
                //
                // 말풍선 하나를 통째로 담는 Item이다. 꼬리와 이음매까지 같이
                // 페이드시키려면 조각마다 opacity를 주는 대신 한 겹으로 묶어야
                // 한다 — 조각마다 주면 서로 다른 시점에 사라져 깜빡인다.
                Item {
                    id: label

                    anchors.horizontalCenter: parent.horizontalCenter
                    anchors.bottom: parent.top
                    anchors.bottomMargin: root.theme.dockPad + root.theme.labelGap
                    width: labelText.width + 2 * root.theme.labelPadH
                    height: root.theme.labelHeight
                    opacity: hovered.hovered ? 1 : 0
                    visible: opacity > 0

                    Behavior on opacity {
                        NumberAnimation { duration: root.theme.durationFade }
                    }

                    Rectangle {
                        id: bubble

                        anchors.fill: parent
                        radius: root.theme.labelRadius
                        color: root.theme.labelSurface
                        border.width: 1
                        border.color: root.theme.labelBorder
                    }

                    // 꼬리. 정사각형을 45도 돌려 아래 절반만 내놓는다.
                    //
                    // 풍선 **다음에** 그린다. 위 절반을 풍선이 덮는 대신 꼬리가
                    // 풍선의 아래 테두리 위를 덮어 그 자리를 지운다 — 꼬리와 풍선이
                    // 만나는 자리가 꼬리의 45도 변과 나란해져 선이 어긋나지 않는다.
                    //
                    // 전에는 꼬리를 풍선 밑에 깔고 그 자리를 가로 15px 사각형으로
                    // 덮었다. 꼬리의 실제 폭은 그 줄에서 12px이라 양옆으로 1.4px씩
                    // 선이 지워졌고, 그 틈이 꼬리 옆에서 선이 끊긴 것으로 보였다
                    // (사용자 실측). 자르는 자리를 꼬리 모양에 맞추면 틈이 없다.
                    Item {
                        id: labelTail

                        anchors.horizontalCenter: bubble.horizontalCenter
                        anchors.top: bubble.bottom
                        // 테두리 한 줄까지 덮어야 한다. 그 줄 위에서 자르면 풍선의
                        // 아래 선이 꼬리 밑동을 가로지른다.
                        anchors.topMargin: -1
                        width: 2 * root.theme.labelTail
                        height: root.theme.labelTail
                        clip: true

                        Rectangle {
                            // 회전은 사각형의 중심을 축으로 돈다. 중심을 풍선의 바닥
                            // 줄에 두어야 아래 절반만 남는다 (y=1이 그 줄이다).
                            x: (parent.width - width) / 2
                            y: 1 - root.theme.labelTail / 2
                            width: root.theme.labelTail
                            height: root.theme.labelTail
                            rotation: 45
                            color: root.theme.labelSurface
                            border.width: 1
                            border.color: root.theme.labelBorder
                        }
                    }

                    Text {
                        id: labelText
                        anchors.centerIn: bubble
                        text: icon.name
                        color: root.theme.textPrimary
                        font.family: root.theme.fontFamily
                        font.pixelSize: root.theme.labelFontSize
                    }
                }
            }
        }
    }
}
