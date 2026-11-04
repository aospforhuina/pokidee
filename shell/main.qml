// Perennis 셸 진입점.
//
// 여기서는 컴포지터 위에 뜰 surface들을 나열만 한다. 각 조각은 자기 파일에 있다.
//
// root가 QtObject인 이유: Qt 6.7부터 Item 밑에 선언한 Window는 "부모 창의 자식
// 창"으로 취급되는데, root Item에는 부모 창이 없어서 그 Window들이 영영 매핑되지
// 않는다 (visible: true로 선언해도 실제 visible은 false — Dock과 TopBar가 통째로
// 사라진 원인). parent 없이 createObject(null)로 만들면 진짜 최상위 창이 된다.
//
// 프로퍼티에 담아두는 이유: parent가 null이면 GC 대상이라 참조가 필요하다.
//
// Theme도 같은 이유로 프로퍼티에 담고, Dock·TopBar에는 **초기 프로퍼티**로 넘긴다.
// createObject의 두 번째 인자는 컴포넌트가 완성되기 전에 required 프로퍼티를
// 채우므로, 각 파일이 `required property QtObject theme`로 선언할 수 있다.
import QtQuick

QtObject {
    property var theme: Qt.createComponent("Theme.qml").createObject(null)
    // 독과 데스크톱 메뉴가 함께 보는 앱 목록 (Apps.qml).
    property var apps: Qt.createComponent("Apps.qml").createObject(null)
    property var background: Qt.createComponent("Background.qml").createObject(null, { theme: theme })
    // 애플로고 자리의 "Perennis 정보"가 여는 패널. 숨은 채로 만들어 두고 메뉴가 켠다.
    // TopBar보다 먼저 만들어야 한다 — 초기 프로퍼티로 넘기기 때문이다.
    property var about: Qt.createComponent("About.qml").createObject(null, { theme: theme })
    property var dock: Qt.createComponent("Dock.qml").createObject(null, { theme: theme, apps: apps })
    property var topBar: Qt.createComponent("TopBar.qml").createObject(null, { theme: theme, apps: apps, about: about })
}
