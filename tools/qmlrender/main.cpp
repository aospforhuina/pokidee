// QML 조각을 PNG로 뽑는 오프스크린 렌더러 (검증 도구).
//
// 왜 필요한가: 셸 화면은 VM에서만 볼 수 있고, 그마저 사용자 눈이 필요하다.
// 그런데 셸의 QML은 대부분 QtQuick만 쓴다 — LayerShell을 import하는 것은
// 세 창(Dock·TopBar·About)뿐이고, 그 안의 **조각**(말풍선, 드롭다운 패널,
// 버튼)은 그냥 Rectangle/Text/Canvas다. 그 조각을 별도 QML 파일로 떠서
// 이 도구로 그리면 VM에 가기 전에 개발 기계에서 픽셀을 볼 수 있다.
//
//   make -C tools/qmlrender
//   QT_QPA_PLATFORM=offscreen QT_QUICK_BACKEND=software
//   ./tools/qmlrender/qmlrender label-example.qml /tmp/label.png
// (앞 두 환경 변수는 한 줄에 같이 준다)
//
// 여기서는 software로 돌린다 — 도형·선 굵기·정렬·글자 배치는 GL이든 software든
// 같으므로 대부분의 검증에 이걸로 충분하고, 무엇보다 빠르고 확실하다.
//
// 단, **셰이더는 이걸로 검증할 수 없다.** software 백엔드는 ShaderEffect·
// MultiEffect를 조용히 무시하므로, 그런 조각은 VM과 같은 opengl로 돌려야 한다
// (셸은 VM에서 QT_QUICK_BACKEND=opengl로 뜬다 — session.sh 주석 참고).
//
// 한계: 폰트가 다르다. 개발 기계에는 Pretendard가 없어 글자 폭이 VM과
// 다르다. 글자 폭에 따라 달라지는 것(말풍선 크기 등)은 VM에서 다시 봐야 한다.
// 도형·선 굵기·정렬은 그대로 재현된다.
//
// 파일이 바뀌면 다시 띄운다 — QML을 고칠 때마다 이걸 다시 돌려 PNG를 본다.
#include <QGuiApplication>
#include <QImage>
#include <QQuickView>
#include <QTimer>

int main(int argc, char **argv) {
	QGuiApplication app(argc, argv);
	if (argc < 3) {
		qWarning("usage: qmlrender <file.qml> <out.png>");
		return 2;
	}
	QQuickView view;
	// 루트 아이템 크기를 창 크기로 삼는다 — 검증용 QML은 크기를 스스로 정한다.
	view.setResizeMode(QQuickView::SizeViewToRootObject);
	view.setColor(Qt::transparent);
	view.setSource(QUrl::fromLocalFile(QString::fromLocal8Bit(argv[1])));
	if (view.status() != QQuickView::Ready) {
		for (const QQmlError &e : view.errors()) {
			qWarning("%s", qPrintable(e.toString()));
		}
		return 1;
	}
	view.show();
	// Canvas는 그리기가 한 프레임 뒤로 밀린다. 바로 grab하면 빈 그림이 나온다.
	QTimer::singleShot(800, [&]() {
		view.grabWindow().save(QString::fromLocal8Bit(argv[2]));
		app.quit();
	});
	return app.exec();
}
