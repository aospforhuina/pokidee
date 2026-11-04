// Perennis 디자인 토큰 — macOS Mojave 기준.
//
// 셸의 모든 색·크기가 여기 모인다. 디자인을 고칠 때 이 파일만 보면 되도록
// 다른 QML에는 리터럴을 두지 않는다.
//
// 싱글턴(pragma Singleton + qmldir)이 아니라 평범한 컴포넌트인 이유: main.qml이
// Qt.createComponent로 만들어 Dock·TopBar에 초기 프로퍼티로 주입한다. 싱글턴은
// qmldir 위치가 어긋나면 "Theme is not defined"라는 원인 파악이 어려운 오류가 난다.
//
// 값은 Mojave 스크린샷 실측이다 (1920x1080, scale 1). 출처: refs/mojave/screenshots.
// 실측값을 그대로 쓰고, 못 맞추는 것은 그 자리에 이유를 적어 둔다.
//
// 반투명을 아직 안 쓰는 이유: Mojave의 메뉴바와 독은 뒤를 흐리는 유리 재질인데
// 흐림을 아직 넣지 않았다. 흐림 없이 반투명만 두면 뒤가 비치기만 하고 유리처럼
// 보이지 않으므로 그때까지는 불투명하게 둔다. 실측값 자체도 #252525 / #0f0f0f로
// 거의 불투명이라 잃는 것이 적다.
//
// (예전에는 "이 VM은 GPU가 없어 QT_QUICK_BACKEND=software로 그리므로 셰이더를
// 못 쓴다"고 적혀 있었다. 그 판단이 틀렸던 것은 session.sh의 주석 참고.)
import QtQuick

QtObject {
    // ---- 배경 ----
    // 셸에 들어 있는 Mojave 배경화면을 1920x1080으로 줄여 둔 것 (원본
    // 5120x2880은 refs/mojave/screenshots에 있다). 화면 크기와 같아서 그릴 때
    // 축소가 일어나지 않는다.
    readonly property url wallpaper: "assets/mojave-wallpaper.jpg"

    // ---- 색 ----
    // 메뉴바와 독은 서로 다른 회색이다 (실측).
    //
    // #222222인 이유: 예전에 받은 macostopbar.png(1920x33 크롭)는 #252525를
    // 주는데, **직접 찍은 스크린샷 7장이 모두 (34,34,34) = #222222다**
    // (only-finder / back_on_safari-… / more-detail-on-top-bar /
    // maco-style-notification-and-topbar / apple logo clicked /
    // finder-dropmenu-clicked-on-finder / only-note-but-safari-and-finder-is-running).
    // 같은 기기에서 찍힌 쪽이 목표에 가깝다.
    readonly property color barSurface: "#222222"  // 메뉴바 배경
    readonly property color dockSurface: "#0f0f0f" // 독 바탕
    readonly property color dockTopEdge: "#b6b6b6" // 독 위 모서리 1px 하이라이트
    // dockTopEdge **바깥** 1px의 어두운 선. 독 둘레를 한 바퀴 돈다 (실측:
    // 위 (6,9,15) / 왼 (7,10,16) / 오른 (4,6,12) — 그 다음 행·열은 곧바로
    // 배경화면이다). **퍼지는 그림자가 아니다.** 레퍼런스를 세로로 훑어도
    // 이 1px 말고는 어두워지는 구간이 없다.
    //
    // 반투명 검정인 이유: 배경화면이 밝은 곳(15,26,44)에서는 (6,9,15)로,
    // 어두운 곳(13,18,42)에서는 (7,10,16)으로 — 같은 선이 뒤에 따라 다른
    // 값으로 찍혀 있다. 불투명 색 한 값으로는 둘 다 안 나온다.
    readonly property color dockShadow: "#99000000"

    readonly property color textPrimary: "#ffffff" // 메뉴바 글자 (실측: 전부 흰색)
    readonly property color dot: "#8b8b8b"         // 실행 중 표시 점

    // ---- 메뉴바 ----
    // 아래 barHeight는 컴포지터의 TITLEBAR_H(perennis.c)와 같은 값이어야 한다.
    // 어긋나면 최대화한 창의 타이틀바와 메뉴바 높이가 달라 보인다.
    readonly property int barHeight: 22
    readonly property int barPadding: 21 // 실측 좌 21, 우 24
    readonly property int barSpacing: 20 // 실측 19~21
    // 로고 자리(레퍼런스의 사과 자리). 흰 원 대신 U+2726(✦)을 글자로 그린다
    // (사용자 결정 2026-11-04). **글자 크기(pixelSize)다** — 원 지름이 아니다.
    //
    // 18인 이유: 레퍼런스의 사과 글리프는 잉크 폭 11이었다. 렌더해 재 보니 ✦는
    // pixelSize 18에서 잉크 11x11로 그 폭에 맞는다 (16→9, 20→12, 22→12x14,
    // 24→14). 세로로는 잉크 중심이 글자 상자의 중심에서 0.5px 위라 그냥 가운데
    // 맞추면 된다.
    //
    // **Pretendard에 U+2726이 없다.** Qt가 폴백 폰트로 그린다 (개발 기계:
    // DejaVu Sans). 네모(□)로 나오지는 않는 것을 렌더해 확인했지만, 모양과
    // 굵기는 폴백 폰트의 것이라 그 폰트가 없는 기기에서는 안 나올 수 있다.
    readonly property int appleMarkSize: 18

    // ---- 독 ----
    readonly property int iconSize: 56   // 실측. 아이콘이 타일을 꽉 채운다
    readonly property int dockGap: 12    // 실측 아이콘 중심 간격 68 - 아이콘 56
    readonly property int dockPad: 12    // 독 높이 80 = 아이콘 56 + 2 * 12
    readonly property int dockRadius: 6  // 실측. 위 모서리에만 적용된다 (Dock.qml)

    // ---- 실행 중 표시 ----
    // Mojave는 아이콘 아래 작은 점 하나다 (가로 막대가 아니다).
    readonly property int dotSize: 4
    // 화면 바닥에서 점 아래까지. 레퍼런스 넷이 모두 2다 (only-finder /
    // only-note-but-safari-and-finder-is-running / back_on_safari_with_front_of_finder
    // / not-running-anything-apps-ignore-finder — 마지막 것은 독 높이만큼
    // 잘라낸 크롭인데 거기서도 2다). 예전 값 3은 실측이 아니었다.
    readonly property int dotMargin: 2

    // ---- 호버 라벨 (앱 이름) ----
    // 실측: new-ref-11-2/hover-on-mail.png (Mail 아이콘 위에 뜬 말풍선).
    // 풍선 53x26, 바탕 #2d2d2d, 1px #c0c0c0 테두리, 그 바깥 1px 검정 그림자,
    // 아래 가운데에 45도 꼬리. 꼬리 끝은 뾰족하지 않고 반지름 2px로 둥글다.
    //
    // 풍선·꼬리·그림자를 Dock.qml의 Canvas 하나가 한 붓으로 그린다. 조각으로
    // 나눠 그리면 꼬리와 풍선이 만나는 자리에서 테두리가 어긋난다 — 사각형을
    // 45도 돌려 꼬리를 만들고 풍선 아래 선을 지우던 예전 방식은, 지운 폭이
    // 꼬리보다 넓어 선이 끊겨 보였다 (사용자 실측).
    //
    // labelGap은 독 위 모서리부터 **풍선 아래**까지다 (실측: 풍선 바닥 y=45,
    // 독 위 모서리 y=63 → 18). 풍선 아래에는 꼬리와 그림자가 더 있으므로
    // Dock.qml이 그만큼 앵커에서 빼 준다.
    readonly property color labelSurface: "#2d2d2d"
    readonly property color labelBorder: "#c0c0c0"
    readonly property color labelShadow: "#000000" // 테두리 바깥 1px (실측: 순수 검정)
    readonly property int labelHeight: 26
    readonly property int labelPadH: 13
    readonly property int labelRadius: 4
    readonly property int labelFontSize: 12
    // 꼬리 반폭 = 아래로 내려가는 높이 (45도 변). 실측: 풍선 아래 테두리
    // (y=45,46)를 지나 y=47에서 폭 14로 시작한다 — 반폭 7이다. 렌더해 대조해도
    // 7이 그 줄을 그대로 재현한다 (tools/qmlrender/label-example.qml).
    readonly property int labelTail: 7
    // 꼬리 끝 둥글기. 2면 꼬리가 마름모로 뾰족해 "각져" 보인다(사용자 실측) —
    // 3이면 폭 14·12·10·8 다음에 7로 끝나 레퍼런스의 둥근 끝과 맞는다.
    readonly property int labelTailTip: 3
    readonly property int labelGap: 18  // 독 위 모서리부터 풍선 아래까지 (실측)
    // 그림자가 바깥으로 나가는 폭. Canvas는 아이템 경계 밖에 그릴 수 없으므로
    // (잘린다) 이만큼 안쪽에 풍선을 그리고 그 띠를 그림자에 내준다. Dock은
    // 표면 높이(labelArea)를 잡을 때도 이 값을 써야 한다.
    readonly property int labelSlack: 2

    // ---- 메뉴 드롭다운 ----
    // 값은 레퍼런스 실측이다 (refs/mojave/screenshots/findermenus.png, Finder File 메뉴).
    // 픽셀에서 직접 잰 값이라 눈으로 고른 것과 다르다 — 특히 왼쪽 여백(22)과
    // 구분선(전체 폭, 2px)은 눈으로는 알 수 없던 값이다.
    //
    // menuMaxHeight는 표면 높이를 정한다 — 컴포지터가 layer surface를 첫 commit
    // 에서만 configure하므로(perennis.c의 layer_surface_handle_commit) 메뉴가
    // 열릴 때 표면을 늘릴 수 없다. 처음부터 이만큼 확보해 두고 입력만 마스크로
    // 좁힌다 (Dock이 라벨 띠를 확보해 두는 것과 같다). 이보다 긴 메뉴는 잘린다.
    readonly property int menuMaxHeight: 420
    readonly property int menuItemHeight: 19      // 실측: 글자 줄 간격
    readonly property int menuSeparatorHeight: 12 // 실측: 구분선이 차지하는 칸
    readonly property int menuSeparatorWidth: 2   // 실측
    readonly property int menuWidth: 253          // 실측
    readonly property int menuPadTop: 3           // 실측: 패널 위에서 첫 항목까지
    readonly property int menuPadLeft: 22         // 실측: 항목 글자 왼쪽. 넉넉하다
    readonly property int menuPadRight: 10        // 실측: 바로가기 오른쪽
    // 항목 글자와 바로가기 사이의 **최소** 간격. 레퍼런스에는 상수로 잡히지
    // 않는다 — 실측 35("Hide Others" ⌥⌘H)·53("Hide Finder" ⌘H)으로, 바로가기
    // 열이 오른쪽 정렬이라 남는 자리가 그때그때 다르기 때문이다. 그래서 이 값은
    // "이름이 길어도 바로가기에 닿지 않게" 하는 하한일 뿐이고, 레퍼런스의 두
    // 줄은 이름이 짧아 어차피 이 하한에 걸리지 않는다 (35·53 > 10).
    readonly property int menuShortcutGap: 10
    readonly property int menuTitlePad: 10        // 실측: 상단바 제목 좌우 여백
    readonly property int menuRadius: 6           // 실측: 아래 모서리에만
    readonly property color menuSurface: "#373737"
    readonly property color menuBorder: "#000000"    // 실측: 패널 사방 1px 검은 선
    readonly property color menuHighlight: "#034cda" // 실측 (선택된 제목·항목)
    readonly property color menuDisabled: "#787878"  // 실측
    readonly property color separator: "#5a5a5a"     // 실측

    // ---- 글자 ----
    // 셸 텍스트는 전부 이 패밀리로 그린다 (TopBar·Dock의 모든 Text).
    //
    // 폰트 파일은 저장소의 fonts/에 있고 **설치해야** 쓸 수 있다 —
    // ~/.local/share/fonts/에 복사하고 `fc-cache -f`. Pretendard 9개 웨이트가
    // 한 패밀리("Pretendard")라 Regular/Bold가 저절로 골라진다.
    //
    // 왜 지정하는가: 지정하지 않으면 Qt가 DejaVu Sans를 고르는데, macOS 룩에서
    // 폰트가 가장 큰 격차다 (실측: VM의 기본 sans-serif가 DejaVu Sans).
    readonly property string fontFamily: "Pretendard"
    readonly property int fontSize: 13
    readonly property int fontSizeIcon: 20 // 아이콘이 없을 때의 글자 폴백

    // ---- 애니메이션 ----
    readonly property int durationFade: 120
}
