// Pokidee 디자인 토큰.
//
// 셸의 모든 색·크기·반경·이징이 여기 모인다. 디자인을 고칠 때 이 파일만 보면
// 되도록, 다른 QML에는 리터럴을 두지 않는다.
//
// 싱글턴(pragma Singleton + qmldir)이 아니라 평범한 컴포넌트인 이유: main.qml이
// Qt.createComponent로 만들어 Dock·TopBar에 초기 프로퍼티로 주입한다. 싱글턴은
// qmldir 위치가 어긋나면 "Theme is not defined"라는 원인 파악이 어려운 오류가
// 나고, 이 구조(engine.load가 경로로 로드)에서는 얻을 게 없다.
//
// 값은 M5 1차에서 아직 macOS 실측이 아니라 현재 화면을 그대로 옮긴 것이다.
// 레퍼런스 스크린샷을 받아 여기만 고치면 셸 전체가 따라온다 (C++ 재빌드 불필요).
import QtQuick

QtObject {
    // ---- 색 ----
    // 셸 창(상단바·독)의 반투명 배경. 검정 바탕 위에서 #161618로 읽힌다.
    readonly property color surface: "#cc1c1c1e"
    readonly property color surfaceBorder: "#33ffffff"

    readonly property color textPrimary: "#f2f2f7"   // 앱 이름, 시계, 밑줄
    readonly property color textSecondary: "#d0d0d5" // 메뉴, 상태 아이콘

    // 독 타일의 세 가지 상태.
    readonly property color tile: "#2c2c2e"
    readonly property color tileHover: "#3a3a3c"
    readonly property color tilePressed: "#4a4a4c"

    // ---- 크기 / 여백 ----
    readonly property int barHeight: 28
    readonly property int barPadding: 14  // 바 좌우 끝 여백
    readonly property int barSpacing: 18  // 바 안 항목 사이

    readonly property int iconSize: 48
    readonly property int dockGap: 10
    readonly property int dockPad: 10
    readonly property int dockBottomInset: 8 // 독 아래 시각적 틈

    // ---- 반경 ----
    readonly property int dockRadius: 18
    readonly property int tileRadius: 12
    readonly property real underlineRadius: 1.5

    // ---- 글자 ----
    readonly property int fontSize: 13
    readonly property int fontSizeIcon: 20

    // ---- 밑줄(실행 중 표시) ----
    readonly property int underlineWidth: 16
    readonly property int underlineHeight: 3
    readonly property int underlineMargin: 4

    // ---- 아이콘 ----
    readonly property int iconRequestSize: 32 // 테마에서 받아올 픽셀 크기
    readonly property int tilePressScale: 0.92

    // ---- 애니메이션 ----
    readonly property int durationColor: 120
    readonly property int durationScale: 90
    readonly property int durationHover: 120
}
