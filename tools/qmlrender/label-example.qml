// 독 호버 말풍선의 검증 조각. Dock.qml의 라벨과 **같은 식**을 쓴다 —
// Theme.qml을 그대로 읽고, paint 함수와 크기·앵커 계산도 Dock.qml에서 옮겨 온
// 것이다. Dock.qml은 LayerShell 모듈이 있어야 로드되지만(Qt6에서는 그 모듈이
// 개발 기계에 없다) 라벨 자체는 QtQuick만 쓴다. 그 부분만 떼어 여기서 그리면
// VM에 가기 전에 픽셀을 볼 수 있다.
//
//   make -C tools/qmlrender
//   QT_QPA_PLATFORM=offscreen QT_QUICK_BACKEND=software \
//       ./tools/qmlrender/qmlrender label-example.qml /tmp/label.png
//
// 배경은 레퍼런스의 남색 벽지(#1c2a4d)를 흉내 낸 것이다. 아래 띠는 독 바탕과
// 위 모서리 하이라이트(Theme.dockSurface / dockTopEdge) — 꼬리 끝에서 독까지의
// 거리를 레퍼런스와 맞추려면 그 경계가 있어야 한다.
//
// 레퍼런스 실측 (new-ref-11-2/hover-on-mail.png, 105x143):
//   풍선    y=21..44 (24px), 좌우 테두리 x=24 / x=76
//   그림자  테두리 바깥 1px, 순수 검정 (x=23 / x=77)
//   꼬리    y=45(14px) 12 10 10 8 6 4 2 — 45도, 끝이 반지름 2px로 둥글다
//   독      y=63부터 (위 모서리 하이라이트가 x=2에서도 보인다)
//   꼬리 끝에서 독까지 9px (y=54 → 63)
//
// 대조 결과 (2026-11-02, 렌더한 PNG를 같은 잣대로 스캔):
//   좌우 단면이 정확히 0,0,0 / 192,192,192 / 45,45,45 (레퍼런스와 일치)
//   꼬리 폭 앞 세 줄이 14, 12, 10으로 레퍼런스와 일치
//   (레퍼런스는 리샘플링된 이미지라 아래 몇 줄은 안티에일리어싱으로 번져
//    있고, 네 줄째의 1px 차이는 여기서 정확히 맞출 수 없다)
import QtQuick

Rectangle {
    id: root
    width: 140
    height: 140
    color: "#1c2a4d" // 레퍼런스 배경(남색 벽지)

    // Dock.qml이 main.qml에서 받는 것과 같다 (싱글턴이 아니라 주입되는 컴포넌트).
    // 경로는 이 파일 기준이다 — Theme.qml은 shell/에 있다.
    property var theme: Qt.createComponent("../../shell/Theme.qml").createObject(root)

    // 독 바탕과 위 모서리. 꼬리 끝과의 거리를 재려면 경계가 필요하다.
    readonly property int dockPad: root.theme.dockPad
    readonly property int iconSize: root.theme.iconSize

    Rectangle {
        id: dockSlab
        width: parent.width
        height: root.iconSize + 2 * root.dockPad
        anchors.bottom: parent.bottom
        color: root.theme.dockSurface
        border.width: 1
        border.color: root.theme.dockTopEdge
    }

    // Dock.qml의 paintLabel과 같은 함수 (theme만 root.theme로 바뀌었다).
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

    // Dock.qml은 라벨을 **아이콘 위**에 붙인다 (anchors.bottom: parent.top,
    // parent가 아이콘 칸). 그 자리를 여기서도 그대로 만든다 — 독 상단에 바로
    // 붙이면 아이콘 위 여백(dockPad)만큼 어긋나 꼬리 끝과 독 사이 거리가 안 맞는다.
    Item {
        id: iconMarker
        width: root.iconSize
        height: root.iconSize
        anchors.horizontalCenter: parent.horizontalCenter
        y: dockSlab.y + root.dockPad
    }

    // Dock.qml의 라벨 아이템과 **같은 식**이다.
    Item {
        id: label
        readonly property int slack: root.theme.labelSlack

        anchors.horizontalCenter: parent.horizontalCenter
        anchors.bottom: iconMarker.top
        anchors.bottomMargin: root.theme.labelGap + label.slack
            - root.theme.labelTailTip / Math.SQRT2
        width: Math.round(labelText.width) + 2 * root.theme.labelPadH + 2 * slack
        height: root.theme.labelHeight + root.theme.labelTail + 2 * slack

        Canvas {
            anchors.fill: parent
            onPaint: root.paintLabel(getContext("2d"), width, height)
        }

        Text {
            id: labelText
            anchors.centerIn: parent
            anchors.verticalCenterOffset: -root.theme.labelTail / 2
            text: "Mail"
            color: root.theme.textPrimary
            font.family: root.theme.fontFamily
            font.pixelSize: root.theme.labelFontSize
        }
    }
}
