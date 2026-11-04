// Perennis 배경 — 화면 전체를 덮는 배경화면.
//
// 컴포지터는 배경을 그리지 않는다(검정으로만 지운다). Mojave 룩은 배경화면 위에
// 메뉴바와 독이 얹힌 모습이고, 배경이 없으면 독(#0f0f0f)이 검정에 묻힌다.
//
// layer를 Background로 두면 일반 창보다 아래라서 클릭을 가로채지 않는다.
import QtQuick
import org.kde.layershell as LayerShell

Window {
    id: root

    required property QtObject theme

    // 네 변을 모두 앵커해야 화면을 꽉 채운다 (크기를 직접 정하지 않는다).
    LayerShell.Window.anchors: LayerShell.Window.AnchorTop
        | LayerShell.Window.AnchorBottom
        | LayerShell.Window.AnchorLeft
        | LayerShell.Window.AnchorRight
    LayerShell.Window.layer: LayerShell.Window.LayerBackground
    LayerShell.Window.keyboardInteractivity: LayerShell.Window.KeyboardInteractivityNone

    visible: true
    flags: Qt.FramelessWindowHint
    color: "black"

    Image {
        anchors.fill: parent
        source: root.theme.wallpaper
        // 배경화면과 화면 비율이 다르면 늘리지 않고 넘치는 쪽을 잘라낸다.
        fillMode: Image.PreserveAspectCrop
    }
}
