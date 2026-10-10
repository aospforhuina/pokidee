// Pokidee 셸 진입점.
//
// 존재 이유는 하나: QML에는 프로세스 스폰 기능이 없어서 앱 실행만 C++이 맡는다.
// 그리는 건 전부 main.qml이 한다 (Qt Quick Controls 같은 스톡 위젯 없음).
#include <QGuiApplication>
#include <QQmlApplicationEngine>
#include <QQmlContext>
#include <QObject>
#include <QProcess>
#include <QUrl>

class Launcher : public QObject {
	Q_OBJECT
public:
	using QObject::QObject;

	// 셸에 넘겨 백그라운드로 띄운다 (예: "foot", "foot -e vim").
	Q_INVOKABLE void launch(const QString &command) {
		if (command.isEmpty()) {
			return;
		}
		QProcess::startDetached(QStringLiteral("/bin/sh"),
			{QStringLiteral("-c"), command});
	}
};

int main(int argc, char *argv[]) {
	// QGuiApplication 생성 전에 호출해야 한다. 이래야 모든 창이
	// wlr-layer-shell surface가 된다. (layer-shell-qt QML 모듈은 이걸
	// 너무 늦게 호출해서 실패한다.)
	qputenv("QT_WAYLAND_SHELL_INTEGRATION", "layer-shell");

	QGuiApplication app(argc, argv);

	Launcher launcher;

	QQmlApplicationEngine engine;
	engine.rootContext()->setContextProperty(QStringLiteral("launcher"), &launcher);

	const QString qmlPath = argc > 1
		? QString::fromLocal8Bit(argv[1])
		: QStringLiteral("main.qml");
	engine.load(QUrl::fromLocalFile(qmlPath));
	if (engine.rootObjects().isEmpty()) {
		return 1;
	}

	return app.exec();
}

#include "main.moc"
