// Pokidee 셸 진입점.
//
// 여기서는 컴포지터 위에 뜰 surface들을 나열만 한다. 각 조각은 자기 파일에 있다.
// root가 Item인 이유: Window 두 개(Dock, TopBar)를 한 프로세스에서 띄우기 위해서다.
// (Item의 기본 프로퍼티 data가 자식 Window를 받아준다.)
import QtQuick

Item {
    Dock {}
    TopBar {}
}
