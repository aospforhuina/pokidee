pragma ComponentBehavior: Bound

// Perennis dock — a floating, fully custom-drawn dock.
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
    // Canvas는 아이템 경계 밖에 그릴 수 없어(잘린다) 라벨 아이템이 풍선보다
    // 위아래로 labelSlack만큼 크다 — 그만큼 표면도 높아야 첫 줄이 안 잘린다.
    readonly property int labelArea:
        root.theme.labelGap + root.theme.labelHeight + root.theme.labelSlack

    // 화면에서 표시하는 표면의 전체 높이. 창 배치에 쓰는 exclusionZone은 독
    // 높이(reservedHeight)뿐이다 — 라벨 영역까지 비우면 창이 그만큼 더 뜬다.
    readonly property int surfaceHeight: labelArea + reservedHeight

    // 말풍선과 꼬리를 한 붓으로 그린다. 이음매가 없는 대신, 바깥 1px 검정
    // 그림자와 그 안 1px 회색 테두리를 **stroke 두 번**으로 만든다 — 선은
    // 경로를 중심으로 그려지므로 굵기 4를 먼저 검게, 굵기 2를 그 위에 회색으로
    // 그리면 바깥 1px은 검정, 안쪽 1px은 회색으로 남는다. 마지막에 바탕을 채운다.
    // 안쪽을 깎는 경로가 필요 없어 꼬리 모양도 그대로 살아 있다.
    // 레퍼런스 실측과 대조한 값은 tools/qmlrender/label-example.qml에 있다.
    function paintLabel(ctx, w, h) {
        var slack = root.theme.labelSlack;
        var x0 = slack, x1 = w - slack;
        var y0 = slack, y1 = slack + root.theme.labelHeight;
        var cx = w / 2;
        var r = root.theme.labelRadius;
        var half = root.theme.labelTail;
        var tip = root.theme.labelTailTip;
        var d = tip / Math.SQRT2; // 둥근 끝이 변에 닿는 거리

        ctx.clearRect(0, 0, w, h);
        ctx.beginPath();
        ctx.moveTo(x0 + r, y0);
        ctx.lineTo(x1 - r, y0);
        ctx.arcTo(x1, y0, x1, y0 + r, r);
        ctx.lineTo(x1, y1 - r);
        ctx.arcTo(x1, y1, x1 - r, y1, r);
        ctx.lineTo(cx + half, y1);
        ctx.lineTo(cx + d, y1 + half - d);
        ctx.arcTo(cx, y1 + half, cx - d, y1 + half - d, tip);
        ctx.lineTo(cx - half, y1);
        ctx.lineTo(x0 + r, y1);
        ctx.arcTo(x0, y1, x0, y1 - r, r);
        ctx.lineTo(x0, y0 + r);
        ctx.arcTo(x0, y0, x0 + r, y0, r);
        ctx.closePath();

        ctx.lineJoin = "round";
        ctx.lineWidth = 4;
        ctx.strokeStyle = root.theme.labelShadow;
        ctx.stroke();
        ctx.lineWidth = 2;
        ctx.strokeStyle = root.theme.labelBorder;
        ctx.stroke();
        ctx.fillStyle = root.theme.labelSurface;
        ctx.fill();
    }

    readonly property int launcherWidth:
        apps.launchable.length * root.theme.iconSize
        + Math.max(0, apps.launchable.length - 1) * root.theme.dockGap

    // 좌우로 2px 넓다 — 독 바깥 1px의 어두운 선(dockShadow)이 표면 밖으로는
    // 그려지지 않아(잘린다) 그만큼을 안쪽에 둔다. 독 자체는 좌우 1px씩 들여
    // 놓아 예전과 같은 자리에 같은 폭으로 선다.
    width: 2 * root.theme.dockPad + launcherWidth + 2
    height: surfaceHeight

    // dockTopEdge **바깥** 1px의 어두운 선. 레퍼런스는 밝은 선과 이 선을 겹쳐
    // 그려 독을 배경화면에서 떼어 놓는다 (실측은 Theme.qml의 dockShadow).
    // 독보다 1px 크게 잡아 그 띠를 이 선에 내준다 — 표면 폭도 그만큼 넓다(위).
    Rectangle {
        anchors.fill: slab
        anchors.margins: -1
        // 바깥 반지름 = 안쪽 + 1이어야 두 원호가 동심이다.
        radius: root.theme.dockRadius + 1
        color: "transparent"
        border.width: 1
        border.color: root.theme.dockShadow
    }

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
        anchors.leftMargin: 1
        anchors.rightMargin: 1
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
            // 아래 여백에 놓인다 (Mojave 실측: 점 아래가 화면 바닥에서 2px 위).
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
                // 풍선·꼬리·그림자를 Canvas 하나가 한 붓으로 그린다. 조각을
                // 나눠 그리면 꼬리와 풍선이 만나는 자리에서 테두리가 어긋난다 —
                // 전에는 45도 돌린 사각형으로 꼬리를 만들고 그 위를 덮어 풍선의
                // 아래 선을 지웠는데, 지운 폭이 꼬리보다 넓어 선이 끊겨 보였다
                // (사용자 실측). 한 경로로 이어 그리면 이음매 자체가 없다.
                //
                // 크기에 labelSlack을 두 번 더하는 이유: Canvas는 아이템 밖으로
                // 그릴 수 없다(잘린다). 그림자가 나가는 만큼을 아이템 안쪽에 둔다.
                // 폭·높이를 정수로 맞추는 것도 필수다 — 소수점이면 1px 선이 두
                // 줄로 번진다 (검증: tools/qmlrender/label-example.qml).
                Item {
                    id: label

                    readonly property int slack: root.theme.labelSlack

                    // 풍선 아래가 아이콘 위에서 (labelGap + slack - tip)만큼 위에
                    // 오게 한다 — labelSlack은 그림자가 아이템 안에서 나가는
                    // 여백이고, 꼬리 끝은 아이템 아래에서 tip / √2 위에 있다.
                    // 그래야 꼬리 끝과 아이콘 위 사이가 실측(9px)과 맞는다.
                    // (Frame(childrenRect)로 렌더해 확인: 풍선 아래와 아이콘 위
                    //  사이가 18px로 labelGap과 정확히 같고, 꼬리 끝은 9.6px 위다.)
                    anchors.horizontalCenter: parent.horizontalCenter
                    anchors.bottom: parent.top
                    anchors.bottomMargin: root.theme.labelGap + label.slack
                        - root.theme.labelTailTip / Math.SQRT2
                    width: Math.round(labelText.width) + 2 * root.theme.labelPadH
                        + 2 * label.slack
                    height: root.theme.labelHeight + root.theme.labelTail + 2 * label.slack
                    opacity: hovered.hovered ? 1 : 0
                    visible: opacity > 0

                    Behavior on opacity {
                        NumberAnimation { duration: root.theme.durationFade }
                    }

                    Canvas {
                        anchors.fill: parent
                        onPaint: root.paintLabel(getContext("2d"), width, height)
                    }

                    Text {
                        id: labelText
                        anchors.centerIn: parent
                        // 글자는 꼬리가 아니라 풍선 가운데에 온다.
                        anchors.verticalCenterOffset: -root.theme.labelTail / 2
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
