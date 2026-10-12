// Pokidee 셸 진입점.
//
// QML에는 없는 두 가지만 C++이 맡는다: 앱 실행(QProcess)과 창 목록(Wayland).
// 그리는 건 전부 main.qml이 한다 (Qt Quick Controls 같은 스톡 위젯 없음).
#include <QGuiApplication>
#include <QQmlApplicationEngine>
#include <QQmlContext>
#include <QAbstractListModel>
#include <QByteArray>
#include <QHash>
#include <QList>
#include <QObject>
#include <QProcess>
#include <QSocketNotifier>
#include <QString>
#include <QStringList>
#include <QUrl>
#include <QVariant>

#include <wayland-client.h>

#include "wlr-foreign-toplevel-management-unstable-v1-client-protocol.h"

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

// Dock에 뜰 창 목록.
//
// 컴포지터가 광고하는 zwlr_foreign_toplevel_management_v1을 **자체 Wayland 연결**로
// 직접 받는다 — Qt Wayland의 내부 API를 건드리지 않으면서 layer-shell 통합과도
// 겹치지 않는 유일한 방법이다.
//
// 창은 전부 담지만 rowCount()는 **최소화된 창만** 센다. Dock이 그리는 것이 그것뿐이고,
// 그래야 QML의 행 번호가 activate()가 받는 행 번호와 같아진다. 복원되면 그 창은
// 목록에서 빠지고 타일이 사라진다 — 그게 이 UI의 전부다.
class WindowList : public QAbstractListModel {
	Q_OBJECT
	// QML에서 타일 개수와 구분선을 켜고 끄는 데 쓴다. rowCount()는 함수라
	// 프로퍼티로 바인딩할 수 없어서 따로 노출한다.
	Q_PROPERTY(int count READ count NOTIFY countChanged)
public:
	enum Role {
		AppIdRole = Qt::UserRole + 1,
		TitleRole,
	};

	explicit WindowList(QObject *parent = nullptr);
	~WindowList() override;

	int rowCount(const QModelIndex &parent = QModelIndex()) const override;
	QVariant data(const QModelIndex &index, int role) const override;
	QHash<int, QByteArray> roleNames() const override;

	int count() const;

	// Dock에서 타일을 클릭했을 때. 컴포지터가 되살리고 포커스를 준다.
	Q_INVOKABLE void activate(int row);

signals:
	void countChanged();

private:
	struct Window {
		zwlr_foreign_toplevel_handle_v1 *handle;
		QString appId;
		QString title;
		bool minimized;
	};

	// 프로토콜은 창마다 title·app_id·state를 따로 보내고 마지막에 done을 보낸다.
	// 이벤트는 그대로 받아 적어두고, 실제로 화면을 바꾸는 건 done에서만 한다.
	void commit();
	// 지금 보여야 할 타일들. 개수나 내용이 그대로면 모델을 건드리지 않는다.
	QStringList visibleSnapshot() const;
	// row번째로 보이는(최소화된) 창의 인덱스. 없으면 -1.
	int visibleWindowAt(int row) const;

	void registryGlobal(uint32_t name, const char *interface, uint32_t version);
	void addToplevel(zwlr_foreign_toplevel_handle_v1 *handle);
	void removeToplevel(zwlr_foreign_toplevel_handle_v1 *handle);

	static void registryGlobalCb(void *data, wl_registry *registry, uint32_t name,
		const char *interface, uint32_t version);
	static void registryGlobalRemoveCb(void *data, wl_registry *registry, uint32_t name);
	static void managerToplevelCb(void *data,
		zwlr_foreign_toplevel_manager_v1 *manager,
		zwlr_foreign_toplevel_handle_v1 *handle);
	static void managerFinishedCb(void *data, zwlr_foreign_toplevel_manager_v1 *manager);

	static void handleTitleCb(void *data, zwlr_foreign_toplevel_handle_v1 *handle,
		const char *title);
	static void handleAppIdCb(void *data, zwlr_foreign_toplevel_handle_v1 *handle,
		const char *appId);
	static void handleOutputEnterCb(void *data, zwlr_foreign_toplevel_handle_v1 *handle,
		wl_output *output);
	static void handleOutputLeaveCb(void *data, zwlr_foreign_toplevel_handle_v1 *handle,
		wl_output *output);
	static void handleStateCb(void *data, zwlr_foreign_toplevel_handle_v1 *handle,
		wl_array *state);
	static void handleDoneCb(void *data, zwlr_foreign_toplevel_handle_v1 *handle);
	static void handleClosedCb(void *data, zwlr_foreign_toplevel_handle_v1 *handle);

	QList<Window> m_windows;
	QStringList m_visible;

	wl_display *m_display = nullptr;
	wl_registry *m_registry = nullptr;
	// activate()가 좌석을 요구한다. Qt가 쓰는 연결과는 별개라 여기서도 받아둔다.
	wl_seat *m_seat = nullptr;
	zwlr_foreign_toplevel_manager_v1 *m_manager = nullptr;
	QSocketNotifier *m_notifier = nullptr;

	static const zwlr_foreign_toplevel_manager_v1_listener managerListener;
	static const zwlr_foreign_toplevel_handle_v1_listener handleListener;
};

const zwlr_foreign_toplevel_manager_v1_listener WindowList::managerListener = {
	.toplevel = managerToplevelCb,
	.finished = managerFinishedCb,
};

const zwlr_foreign_toplevel_handle_v1_listener WindowList::handleListener = {
	.title = handleTitleCb,
	.app_id = handleAppIdCb,
	.output_enter = handleOutputEnterCb,
	.output_leave = handleOutputLeaveCb,
	.state = handleStateCb,
	.done = handleDoneCb,
	.closed = handleClosedCb,
};

WindowList::WindowList(QObject *parent) : QAbstractListModel(parent) {
	m_display = wl_display_connect(nullptr);
	if (m_display == nullptr) {
		qWarning("pokidee-shell: cannot reach the compositor, no window list");
		return;
	}

	m_registry = wl_display_get_registry(m_display);
	static const wl_registry_listener registryListener = {
		.global = registryGlobalCb,
		.global_remove = registryGlobalRemoveCb,
	};
	wl_registry_add_listener(m_registry, &registryListener, this);

	// 두 번 왕복한다: 첫 번째로 global들을 받고, 두 번째로 각 global이 보낸
	// 초기 이벤트(이미 떠 있던 창들)를 받는다. 이래야 Dock이 처음 뜰 때부터
	// 최소화된 창이 보인다.
	wl_display_roundtrip(m_display);
	wl_display_roundtrip(m_display);

	// Wayland의 fd를 Qt 이벤트 루프에 붙인다. 별도 스레드가 필요 없다.
	m_notifier = new QSocketNotifier(wl_display_get_fd(m_display),
		QSocketNotifier::Read, this);
	connect(m_notifier, &QSocketNotifier::activated, this,
		[this](QSocketDescriptor, QSocketNotifier::Type) {
			if (wl_display_dispatch(m_display) < 0) {
				m_notifier->setEnabled(false);
			}
		});

	commit();
}

WindowList::~WindowList() {
	// QSocketNotifier가 먼저 죽어야 dispatch가 끊긴 fd를 건드리지 않는다.
	delete m_notifier;
	if (m_manager != nullptr) {
		zwlr_foreign_toplevel_manager_v1_destroy(m_manager);
	}
	if (m_seat != nullptr) {
		wl_seat_destroy(m_seat);
	}
	if (m_registry != nullptr) {
		wl_registry_destroy(m_registry);
	}
	if (m_display != nullptr) {
		wl_display_disconnect(m_display);
	}
}

int WindowList::rowCount(const QModelIndex &parent) const {
	return parent.isValid() ? 0 : m_visible.size();
}

int WindowList::count() const {
	return m_visible.size();
}

QVariant WindowList::data(const QModelIndex &index, int role) const {
	const int row = visibleWindowAt(index.row());
	if (row < 0) {
		return QVariant();
	}
	const Window &window = m_windows.at(row);
	switch (role) {
	case AppIdRole:
		return window.appId;
	case TitleRole:
		return window.title;
	default:
		return QVariant();
	}
}

QHash<int, QByteArray> WindowList::roleNames() const {
	return {
		{AppIdRole, "appId"},
		{TitleRole, "title"},
	};
}

void WindowList::activate(int row) {
	const int index = visibleWindowAt(row);
	if (index < 0 || m_seat == nullptr) {
		return;
	}
	zwlr_foreign_toplevel_handle_v1_activate(m_windows.at(index).handle, m_seat);
	// 컴포지터가 상태를 되돌려 보내면 tile이 사라진다. 여기서 지우지 않는다.
	wl_display_flush(m_display);
}

QStringList WindowList::visibleSnapshot() const {
	QStringList visible;
	for (const Window &window : m_windows) {
		if (window.minimized) {
			visible << window.appId + QLatin1Char('\n') + window.title;
		}
	}
	return visible;
}

int WindowList::visibleWindowAt(int row) const {
	if (row < 0) {
		return -1;
	}
	int seen = 0;
	for (int i = 0; i < m_windows.size(); i++) {
		if (m_windows.at(i).minimized && seen++ == row) {
			return i;
		}
	}
	return -1;
}

void WindowList::commit() {
	QStringList visible = visibleSnapshot();
	if (visible == m_visible) {
		return;
	}
	beginResetModel();
	m_visible = visible;
	endResetModel();
	emit countChanged();
}

void WindowList::registryGlobal(uint32_t name, const char *interface, uint32_t version) {
	if (qstrcmp(interface, zwlr_foreign_toplevel_manager_v1_interface.name) == 0
			&& m_manager == nullptr) {
		// v1이면 충분하다: title·app_id·state·done·closed와 activate가 전부 v1이고,
		// v3에서 늘어난 parent 이벤트 핸들러를 빈 채로 둘 필요가 없다.
		m_manager = static_cast<zwlr_foreign_toplevel_manager_v1 *>(
			wl_registry_bind(m_registry, name,
				&zwlr_foreign_toplevel_manager_v1_interface, 1));
		zwlr_foreign_toplevel_manager_v1_add_listener(m_manager, &managerListener, this);
	} else if (qstrcmp(interface, wl_seat_interface.name) == 0 && m_seat == nullptr) {
		m_seat = static_cast<wl_seat *>(
			wl_registry_bind(m_registry, name, &wl_seat_interface, 1));
	}
}

void WindowList::addToplevel(zwlr_foreign_toplevel_handle_v1 *handle) {
	Window window;
	window.handle = handle;
	window.minimized = false;
	m_windows.append(window);
	zwlr_foreign_toplevel_handle_v1_add_listener(handle, &handleListener, this);
}

void WindowList::removeToplevel(zwlr_foreign_toplevel_handle_v1 *handle) {
	for (int i = 0; i < m_windows.size(); i++) {
		if (m_windows.at(i).handle == handle) {
			m_windows.removeAt(i);
			break;
		}
	}
	zwlr_foreign_toplevel_handle_v1_destroy(handle);
}

void WindowList::registryGlobalCb(void *data, wl_registry *registry, uint32_t name,
		const char *interface, uint32_t version) {
	Q_UNUSED(registry);
	static_cast<WindowList *>(data)->registryGlobal(name, interface, version);
}

void WindowList::registryGlobalRemoveCb(void *data, wl_registry *registry, uint32_t name) {
	Q_UNUSED(data);
	Q_UNUSED(registry);
	Q_UNUSED(name);
}

void WindowList::managerToplevelCb(void *data, zwlr_foreign_toplevel_manager_v1 *manager,
		zwlr_foreign_toplevel_handle_v1 *handle) {
	Q_UNUSED(manager);
	static_cast<WindowList *>(data)->addToplevel(handle);
}

void WindowList::managerFinishedCb(void *data, zwlr_foreign_toplevel_manager_v1 *manager) {
	// 컴포지터가 창 목록을 거둬갔다. 이 매니저는 죽은 객체라 다시 쓰지 않는다.
	WindowList *self = static_cast<WindowList *>(data);
	zwlr_foreign_toplevel_manager_v1_destroy(manager);
	self->m_manager = nullptr;
}

void WindowList::handleTitleCb(void *data, zwlr_foreign_toplevel_handle_v1 *handle,
		const char *title) {
	WindowList *self = static_cast<WindowList *>(data);
	for (Window &window : self->m_windows) {
		if (window.handle == handle) {
			window.title = QString::fromUtf8(title);
			return;
		}
	}
}

void WindowList::handleAppIdCb(void *data, zwlr_foreign_toplevel_handle_v1 *handle,
		const char *appId) {
	WindowList *self = static_cast<WindowList *>(data);
	for (Window &window : self->m_windows) {
		if (window.handle == handle) {
			window.appId = QString::fromUtf8(appId);
			return;
		}
	}
}

void WindowList::handleOutputEnterCb(void *data, zwlr_foreign_toplevel_handle_v1 *handle,
		wl_output *output) {
	Q_UNUSED(data);
	Q_UNUSED(handle);
	Q_UNUSED(output);
}

void WindowList::handleOutputLeaveCb(void *data, zwlr_foreign_toplevel_handle_v1 *handle,
		wl_output *output) {
	Q_UNUSED(data);
	Q_UNUSED(handle);
	Q_UNUSED(output);
}

void WindowList::handleStateCb(void *data, zwlr_foreign_toplevel_handle_v1 *handle,
		wl_array *state) {
	WindowList *self = static_cast<WindowList *>(data);
	const uint32_t *states = static_cast<const uint32_t *>(state->data);
	const int count = state->size / sizeof(uint32_t);
	for (Window &window : self->m_windows) {
		if (window.handle != handle) {
			continue;
		}
		// state는 바뀐 비트가 아니라 전체 목록이 온다.
		window.minimized = false;
		for (int i = 0; i < count; i++) {
			if (states[i] == ZWLR_FOREIGN_TOPLEVEL_HANDLE_V1_STATE_MINIMIZED) {
				window.minimized = true;
			}
		}
		return;
	}
}

void WindowList::handleDoneCb(void *data, zwlr_foreign_toplevel_handle_v1 *handle) {
	Q_UNUSED(handle);
	static_cast<WindowList *>(data)->commit();
}

void WindowList::handleClosedCb(void *data, zwlr_foreign_toplevel_handle_v1 *handle) {
	WindowList *self = static_cast<WindowList *>(data);
	self->removeToplevel(handle);
	self->commit();
}

int main(int argc, char *argv[]) {
	// QGuiApplication 생성 전에 호출해야 한다. 이래야 모든 창이
	// wlr-layer-shell surface가 된다. (layer-shell-qt QML 모듈은 이걸
	// 너무 늦게 호출해서 실패한다.)
	qputenv("QT_WAYLAND_SHELL_INTEGRATION", "layer-shell");

	QGuiApplication app(argc, argv);

	Launcher launcher;
	WindowList windows;

	QQmlApplicationEngine engine;
	engine.rootContext()->setContextProperty(QStringLiteral("launcher"), &launcher);
	engine.rootContext()->setContextProperty(QStringLiteral("windows"), &windows);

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
