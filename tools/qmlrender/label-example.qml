// 독 호버 말풍선의 검증용 조각 — Dock.qml의 라벨을 Canvas로 다시 그리는 작업의
// 중간 산출물이다. 값은 전부 레퍼런스(hover-on-mail.png) 픽셀 실측이고,
// 이 파일을 qmlrender로 그려서 실측값이 그대로 나오는 것까지 확인했다.
//
//   make -C tools/qmlrender
//   QT_QPA_PLATFORM=offscreen QT_QUICK_BACKEND=software \
//       ./tools/qmlrender/qmlrender label-example.qml /tmp/label.png
//
// 확인된 것 (2026-11-02):
//   - Canvas는 QT_QUICK_BACKEND=software에서 정상 동작한다 (VM과 같은 조건).
//     배경이 투명한 창에서 clearRect → 경로 → stroke 두 번 → fill 순서로 그린다.
//   - 테두리·그림자를 **stroke 두 번**으로 만든다: 굵기 4px 검정을 먼저, 굵기 2px
//     회색을 그 위에, 마지막에 바탕을 채운다. 선은 경로를 중심으로 그려지므로
//     바깥 1px은 검정, 안쪽 1px은 회색으로 남는다 — 안쪽을 깎는 경로가 필요 없다.
//     실측 결과 좌우가 레퍼런스와 완전히 같다: 검정(0,0,0) → 회색(192) → 바탕(45).
//   - **픽셀 정렬이 필수다.** 아이템 위치나 크기가 소수점이면 1px 선이 두 줄로
//     번진다 (실제로 x를 Math.round하지 않았을 때 검정이 31, 회색이 168로 뭉개졌다).
//     그래서 폭을 Math.round하고 x도 Math.round한다.
//
// 아직 안 한 것: Dock.qml에 옮겨 넣기 (CURRENT_STATUS.md 참고).
import QtQuick

Rectangle {
    id: root
    width: 140
    height: 70
    color: "#1c2a4d" // 레퍼런스 배경(남색 벽지)

    // Theme.qml 값 그대로 (검증용 사본 — 옮길 때는 theme를 참조한다)
    readonly property int labelHeight: 26
    readonly property int labelRadius: 4
    readonly property int labelPadH: 13
    readonly property real labelTail: 6 // 꼬리 반폭 = 높이 (45도 변)
    readonly property real labelTailTip: 2 // 꼬리 끝 둥글기
    readonly property string labelSurface: "#2d2d2d"
    readonly property string labelBorder: "#c0c0c0"
    readonly property string labelShadow: "#000000"
    readonly property int labelFontSize: 12

    // 말풍선과 꼬리를 한 붓으로 그린다. 레퍼런스 실측: 바탕 바깥 1px이
    // #c0c0c0, 그 바깥 1px이 검정 그림자, 꼬리는 45도 변으로 아래 6.5px
    // 내려가되 끝이 반지름 2px로 둥글다 (마름모로 그리면 끝이 뾰족해
    // 레퍼런스와 달라 보인다 — 사용자 실측).
    function paintLabel(ctx, w, h) {
        var slack = 2; // 그림자가 바깥으로 2px 나가므로 그만큼 여유를 둔다
        var x0 = slack, x1 = w - slack;
        var y0 = slack, y1 = slack + root.labelHeight;
        var cx = w / 2;
        var r = root.labelRadius;
        var half = root.labelTail;
        var tip = root.labelTailTip;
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
        ctx.strokeStyle = root.labelShadow;
        ctx.stroke();
        ctx.lineWidth = 2;
        ctx.strokeStyle = root.labelBorder;
        ctx.stroke();
        ctx.fillStyle = root.labelSurface;
        ctx.fill();
    }

    Item {
        id: label
        readonly property int slack: 2
        width: Math.round(labelText.width) + 2 * root.labelPadH + 2 * slack
        height: root.labelHeight + root.labelTail + 2 * slack
        // 소수점 위치에 그리면 1px 선이 두 줄로 번진다.
        x: Math.round((parent.width - width) / 2)
        y: 4

        Canvas {
            anchors.fill: parent
            onPaint: root.paintLabel(getContext("2d"), width, height)
        }

        Text {
            id: labelText
            anchors.centerIn: parent
            // 글자는 꼬리가 아니라 풍선 가운데에 있어야 한다.
            anchors.verticalCenterOffset: -root.labelTail / 2
            text: "Mail"
            color: "#f2f2f2"
            font.pixelSize: root.labelFontSize
        }
    }
}
