// Pokidee 셸 진입점.
//
// 여기서는 컴포지터 위에 뜰 surface들을 나열만 한다. 각 조각은 자기 파일에 있다.
//
// root가 QtObject인 이유: Qt 6.7부터 Item 밑에 선언한 Window는 "부모 창의 자식
// 창"으로 취급되는데, root Item에는 부모 창이 없어서 그 Window들이 영영 매핑되지
// 않는다 (visible: true로 선언해도 실제 visible은 false — Dock과 TopBar가 통째로
// 사라진 원인). parent 없이 createObject(null)로 만들면 진짜 최상위 창이 된다.
//
// 프로퍼티에 담아두는 이유: parent가 null이면 GC 대상이라 참조가 필요하다.
import QtQuick

QtObject {
    property var dock: Qt.createComponent("Dock.qml").createObject(null)
    property var topBar: Qt.createComponent("TopBar.qml").createObject(null)
}
