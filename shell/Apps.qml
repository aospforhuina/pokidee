// 셸이 띄우고 주시하는 앱 목록 — 독과 데스크톱 메뉴가 함께 본다.
//
// 한 곳에 모으는 이유: 같은 앱이 두 곳에 적히면 한쪽만 고쳐도 조용히 갈라진다.
// 데스크톱 메뉴의 File(새 창)과 Window(실행 중인 앱)는 독이 띄우는 것과 **같은
// 앱**이어야 하므로, 명령 문자열과 이름을 여기서만 정한다.
//
// appId는 셸의 창 목록(main.cpp)에서 그 앱의 창을 찾는 열쇠다. 편집기가
// "foot -e nano"가 아니라 kate인 이유: 터미널 전용 편집기는 foot과 appId를
// 공유해서 아이콘 둘이 한 창에 같이 켜진다. iconName이 빈 앱은 테마에 아이콘이
// 없다는 뜻이고, 독은 그 자리에 앱 이름 첫 글자를 그린다.
import QtQuick

QtObject {
    readonly property var launchable: [
        { name: "Terminal", command: "foot", appId: "foot", iconName: "foot" },
        { name: "Launcher", command: "fuzzel", appId: "fuzzel", iconName: "" },
        { name: "Editor", command: "kate", appId: "org.kde.kate", iconName: "kate" },
        { name: "Firefox", command: "firefox", appId: "firefox", iconName: "firefox" }
    ]

    // appId로 사람이 읽을 이름을 찾는다 (데스크톱 메뉴의 Window 항목).
    // 목록에 없는 앱은 appId를 그대로 쓴다 — 창이 있다는 사실 자체는 보여야 한다.
    function nameFor(appId) {
        for (var i = 0; i < launchable.length; ++i) {
            if (launchable[i].appId === appId) {
                return launchable[i].name;
            }
        }
        return appId;
    }
}
