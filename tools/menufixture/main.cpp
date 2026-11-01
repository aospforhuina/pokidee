// 메뉴 검증용 앱 (테스트 도구 — 제품 코드가 아니다).
//
// kate나 Firefox의 메뉴로는 모든 경우를 만들 수 없다. 비활성 항목, 숨긴 항목,
// 아주 긴 라벨, 화면보다 긴 메뉴, 밑줄 니모닉 같은 것은 그 앱들이 정한 대로만
// 나온다. 여기서는 그 경우를 전부 손으로 만들어 둔다.
//
// 그리고 **누른 항목을 로그에 남긴다** (/tmp/menufixture.log). 항목 클릭이 앱에
// 도달했는지는 "앱이 그 동작을 했다"로 판단하는 것보다 로그 한 줄이 훨씬
// 분명하다 — 2026-10-31에 dbusmenu.Event의 인자 타입이 틀려 클릭이 조용히
// 죽었을 때, kate가 아무 반응이 없다는 것 말고는 알 길이 없었다.
//
// QtWidgets의 QMenuBar를 쓰면 Qt가 com.canonical.dbusmenu로 자동 export하고
// org_kde_kwin_appmenu로 주소까지 알린다 — kate와 완전히 같은 경로를 탄다.
//
// 빌드: make -C tools/menufixture
//
// 실행: **컴포지터의 환경 변수를 직접 줘야 한다.** 컴포지터는 자기 자식에게만
// WAYLAND_DISPLAY를 물려주므로(session.sh가 띄운 셸과, 그 셸이 띄운 앱들),
// tty나 SSH의 셸에서 그냥 실행하면 Qt가 Wayland를 못 찾고 xcb로 갔다가 죽는다:
//
//   export XDG_RUNTIME_DIR=/run/user/1000
//   export WAYLAND_DISPLAY=wayland-0
//   export QT_QPA_PLATFORM=wayland
//   ./tools/menufixture/menufixture
//
// export를 꼭 붙인다. `A=b C=d`처럼 값만 적은 줄은 **그 셸의 변수**가 될 뿐
// 자식에게 물려지지 않아서, 다음 줄에서 또 xcb로 갔다가 죽는다 (실측).
//
// (소켓 이름은 `ls /run/user/1000/wayland-*`로 확인한다. 컴포지터는
// wl_display_add_socket_auto라 보통 wayland-0이지만 이미 쓰이면 -1이 된다.)
#include <QAction>
#include <QApplication>
#include <QFile>
#include <QMainWindow>
#include <QMenu>
#include <QMenuBar>
#include <QTextStream>

// 로그는 매번 열고 닫는다 — 여러 번 띄워도 앞의 기록이 남고, 앱이 죽어도 남는다.
static void note(const QString &line) {
	QFile file(QStringLiteral("/tmp/menufixture.log"));
	if (file.open(QIODevice::Append | QIODevice::Text)) {
		QTextStream(&file) << line << '\n';
	}
}

// 항목 하나를 만들고, 눌리면 로그를 남기게 한다.
static QAction *logged(QMenu *menu, const QString &menuName, const QString &text) {
	QAction *action = menu->addAction(text);
	QObject::connect(action, &QAction::triggered, action,
		[menuName, text](bool checked) {
			note(QStringLiteral("clicked: %1 / %2%3").arg(menuName, text,
				checked ? QStringLiteral("  [checked]") : QString()));
		});
	return action;
}

int main(int argc, char **argv) {
	// 첫 줄은 QApplication보다 **먼저** 남긴다. 로그 파일이 통째로 없는 것과
	// "떴다가 죽었다"를 가르기 위해서다 — Wayland 연결이 안 되면 QApplication이
	// abort하므로, 그 뒤에 적으면 둘이 똑같이 "파일 없음"으로 보인다.
	note(QStringLiteral("--- menufixture 시작 ---"));

	QApplication app(argc, argv);

	QMainWindow window;
	window.setWindowTitle(QStringLiteral("Menu Fixture"));
	window.resize(560, 320);

	QMenuBar *bar = window.menuBar();

	// ---- File: 니모닉·서브메뉴·구분선·비활성·숨김·런타임 변경 ----
	QMenu *file = bar->addMenu(QStringLiteral("&File"));
	logged(file, QStringLiteral("File"), QStringLiteral("New"));
	logged(file, QStringLiteral("File"), QStringLiteral("&Open…")); // '&'가 새어 나오는지
	QMenu *recent = file->addMenu(QStringLiteral("Open Recent"));
	logged(recent, QStringLiteral("File>Recent"), QStringLiteral("document-1.txt"));
	logged(recent, QStringLiteral("File>Recent"), QStringLiteral("document-2.txt"));
	file->addSeparator();
	QAction *disabled = file->addAction(QStringLiteral("Disabled Item"));
	disabled->setEnabled(false);
	QAction *hidden = file->addAction(QStringLiteral("Hidden Item"));
	hidden->setVisible(false);
	file->addSeparator();

	// 열려 있는 동안 메뉴가 길어지는 경우 (LayoutUpdated).
	int added = 0;
	QAction *addItem = logged(file, QStringLiteral("File"), QStringLiteral("Add Item"));
	// added를 값으로 잡는다 — 참조로 잡으면 지역 변수의 수명에 기대게 된다.
	QObject::connect(addItem, &QAction::triggered, file, [file, added]() mutable {
		++added;
		const QString text = QStringLiteral("Added %1").arg(added);
		logged(file, QStringLiteral("File"), text);
		note(QStringLiteral("menu changed: + %1").arg(text));
	});

	file->addSeparator();
	QAction *quit = file->addAction(QStringLiteral("Quit"));
	QObject::connect(quit, &QAction::triggered, &app, &QApplication::quit);

	// ---- Edit: 긴 라벨·체크 항목·바로가기 ----
	QMenu *edit = bar->addMenu(QStringLiteral("&Edit"));
	logged(edit, QStringLiteral("Edit"), QStringLiteral("Undo"));
	QAction *checkable = logged(edit, QStringLiteral("Edit"), QStringLiteral("Checkable"));
	checkable->setCheckable(true);
	logged(edit, QStringLiteral("Edit"), QStringLiteral("Shortcut Item (Ctrl+N)"));
	edit->addSeparator();
	logged(edit, QStringLiteral("Edit"),
		QStringLiteral("This Label Is Deliberately Long Enough To Need Eliding"));

	// ---- View: 화면보다 긴 메뉴 (클리핑 확인) ----
	QMenu *view = bar->addMenu(QStringLiteral("&View"));
	for (int i = 1; i <= 30; ++i) {
		logged(view, QStringLiteral("View"), QStringLiteral("View Item %1").arg(i));
	}

	window.show();
	// 여기까지 왔으면 창이 떴다는 뜻이다. 위 줄과 이 줄 사이에서 죽었는지도
	// 로그만 보고 알 수 있다.
	note(QStringLiteral("창을 띄웠다 — 메뉴 항목을 눌러 보라"));
	return app.exec();
}
