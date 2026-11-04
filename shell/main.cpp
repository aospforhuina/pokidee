// Perennis 셸 진입점.
//
// QML에는 없는 세 가지만 C++이 맡는다: 앱 실행(QProcess), 창 목록(Wayland),
// 창의 입력 영역(QRegion). 그리는 건 전부 main.qml이 한다
// (Qt Quick Controls 같은 스톡 위젯 없음).
#include <QDBusArgument>
#include <QDBusConnection>
#include <QDBusInterface>
#include <QDBusMessage>
#include <QDBusPendingCallWatcher>
#include <QDBusVariant>
#include <QDir>
#include <QFontDatabase>
#include <QGuiApplication>
#include <QIcon>
#include <QList>
#include <QObject>
#include <QPixmap>
#include <QProcess>
#include <QQmlApplicationEngine>
#include <QQmlContext>
#include <QQuickImageProvider>
#include <QQuickWindow>
#include <QRegion>
#include <QSocketNotifier>
#include <QString>
#include <QStringList>
#include <QUrl>
#include <QVariantList>
#include <QVariantMap>

#include <wayland-client.h>

#include "perennis-appmenu-v1-client-protocol.h"
#include "perennis-session-v1-client-protocol.h"
#include "wlr-foreign-toplevel-management-unstable-v1-client-protocol.h"

class Launcher : public QObject {
	Q_OBJECT
public:
	using QObject::QObject;

	// 셸에 넘겨 백그라운드로 띄운다 (예: "foot", "kate"). 앱은 평범한 데스크톱
	// 창이어야 하므로 셸이 쓰는 layer-shell 통합을 물려주지 않는다.
	Q_INVOKABLE void launch(const QString &command) {
		if (command.isEmpty()) {
			return;
		}
		QProcess process;
		process.setProgram(QStringLiteral("/bin/sh"));
		process.setArguments({QStringLiteral("-c"), command});
		QProcessEnvironment env = QProcessEnvironment::systemEnvironment();
		env.remove(QStringLiteral("QT_WAYLAND_SHELL_INTEGRATION"));
		process.setProcessEnvironment(env);
		// Must be the instance overload: the static startDetached(program, args)
		// builds its own QProcess and would drop the environment above.
		process.startDetached(nullptr);
	}
};

// 창의 입력 영역을 좁힌다.
//
// layer surface는 자기 사각형 **전체**로 입력을 받는다. 독은 라벨이 뜰 자리 때문에
// 실제 독보다 위쪽이 넓은데, 그 띠를 입력에서 빼지 않으면 독 위 33px이 아래 창의
// 클릭을 삼킨다. QML에는 QRegion을 만들 수단이 없어서(이 Qt 빌드에는 Region 값
// 타입이 없다) 이 한 가지만 C++이 맡는다.
//
// Wayland에서는 wl_surface.set_input_region으로 나가고, 컴포지터가 히트 테스트에
// 그걸 존중한다 (wlr_scene_buffer.point_accepts_input).
class WindowMask : public QObject {
	Q_OBJECT
public:
	using QObject::QObject;

	// 창의 입력 영역을 지정한 사각형들로 좁힌다. 좌표는 창 기준이다.
	//
	// 하나로는 안 되는 창이 있다. 상단바는 평소엔 띠에서만 입력을 받지만 메뉴가
	// 열리면 표면 전체를 받아야 한다 — 메뉴 밖을 누르면 닫히는 게 macOS 동작이라
	// 그 클릭을 우리가 받아야 하기 때문이다. 사각형을 여러 개 주면 합집합이
	// 입력 영역이 된다.
	Q_INVOKABLE void setRects(QQuickWindow *window, const QVariantList &rects) {
		if (window == nullptr) {
			return;
		}
		// 플랫폼 창이 없으면 setMask는 조용히 무시된다. create()는 이미 있으면
		// 아무것도 하지 않는다.
		window->create();
		QRegion region;
		for (const QVariant &rect : rects) {
			region += rect.toRect();
		}
		window->setMask(region);
	}
};

// Dock 아이콘. QML의 Image가 "image://icon/foot"처럼 요청하면 freedesktop 아이콘
// 테마에서 찾아 픽스맵으로 돌려준다. 테마에 그 이름이 없으면 빈 픽스맵을 주고,
// Dock은 앱 이름 첫 글자로 되돌아간다. QIcon::fromTheme는 테마에 없으면 hicolor까지
// 훑으므로 앱이 직접 설치한 아이콘(foot, firefox)도 찾아낸다.
class IconProvider : public QQuickImageProvider {
public:
	IconProvider() : QQuickImageProvider(QQuickImageProvider::Pixmap) {}

	QPixmap requestPixmap(const QString &id, QSize *size,
			const QSize &requestedSize) override {
		const int edge = requestedSize.width() > 0 ? requestedSize.width() : 48;
		const QPixmap pixmap = QIcon::fromTheme(id).pixmap(edge, edge);
		if (size != nullptr) {
			*size = pixmap.size();
		}
		return pixmap;
	}
};

// Dock 아이콘 밑줄에 필요한 것만 내보낸다.
//
// 컴포지터가 광고하는 zwlr_foreign_toplevel_management_v1을 **자체 Wayland 연결**로
// 직접 받는다 — Qt Wayland의 내부 API를 건드리지 않으면서 layer-shell 통합과도
// 겹치지 않는 유일한 방법이다.
//
// QML은 프로퍼티 읽기만 의존성으로 잡고 함수 호출은 잡지 못한다. 그래서
// hasWindow(appId) 같은 함수 대신 **창이 있는 앱 id 목록**을 프로퍼티로 내보내고,
// 각 아이콘이 거기서 자기 appId를 찾는다 (Dock.qml의 `running`).
class WindowList : public QObject {
	Q_OBJECT
	// 창이 바뀔 때마다 새 목록이 온다. 내용이 같으면 오지 않는다.
	Q_PROPERTY(QStringList runningApps READ runningApps NOTIFY runningAppsChanged)
	// 지금 앞에 있는 창의 app_id. 앞에 창이 없으면(바탕화면) 빈 문자열이다.
	// 상단바가 앱 이름 자리와 합성 메뉴를 만드는 재료다.
	Q_PROPERTY(QString activeApp READ activeApp NOTIFY activeAppChanged)
	// 숨겨진(최소화된) 창이 하나라도 있는가. 메뉴의 Show All을 켜고 끄는 데 쓴다.
	Q_PROPERTY(bool minimizedExists READ minimizedExists NOTIFY minimizedExistsChanged)
public:
	explicit WindowList(QObject *parent = nullptr);
	~WindowList() override;

	QStringList runningApps() const;
	QString activeApp() const;
	bool minimizedExists() const;

	// Dock 아이콘 클릭. 그 앱의 창을 앞으로 보낸다 — 최소화돼 있었으면 컴포지터가
	// 되살린다(request_activate → focus_toplevel). 최소화된 창이 있으면 그걸 먼저
	// 고른다. 그런 창이 없으면 false를 돌려준다. 호출한 쪽이 새로 띄우라는 뜻이다.
	Q_INVOKABLE bool activateApp(const QString &appId);

	// 아래 넷은 컴포지터의 foreign-toplevel **요청**이다 (M6 4단계가 청취한다).
	// activateApp과 같은 모양: 요청만 보내고, 상태는 컴포지터가 되돌려 보내는
	// 것을 기다린다 — 여기서 m_windows를 손으로 고치지 않는다.
	//
	// Hide <앱>: 그 앱의 보이는 창을 전부 숨긴다.
	Q_INVOKABLE void minimizeApp(const QString &appId);
	// Quit <앱>: 그 앱의 창 전부에 닫기를 요청한다. 앱이 저장할 틈은 준다 —
	// 닫을지는 앱이 정한다.
	Q_INVOKABLE void closeApp(const QString &appId);
	// Hide Others: 그 앱만 남기고 나머지를 숨긴다.
	Q_INVOKABLE void hideOthers(const QString &appId);
	// Show All: 숨긴 창을 전부 되살린다.
	Q_INVOKABLE void showAll();

signals:
	void runningAppsChanged();
	void activeAppChanged();
	void minimizedExistsChanged();

private:
	struct Window {
		zwlr_foreign_toplevel_handle_v1 *handle;
		QString appId;
		// activateApp()이 "사용자가 볼 수 없는 창"을 골라내는 데 쓴다. 밑줄은
		// 이걸 보지 않는다 (보이는 창도 창이므로).
		bool minimized;
		// 컴포지터가 "이 창이 앞에 있다"고 알린 것. 앞 창은 하나뿐이지만
		// 프로토콜이 그렇게 보장하지 않으므로 창마다 들고 있는다 — 목록을 다시
		// 만들 때 마지막 하나가 이긴다.
		bool activated;
	};

	// 프로토콜은 app_id를 보낸 뒤 done으로 "여기까지가 전부"라고 알린다. 그래서
	// 목록을 다시 만드는 건 done에서만 하고, 그 전에 온 이벤트는 적어두기만 한다.
	void refresh();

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
	QStringList m_runningApps;
	QString m_activeApp;
	bool m_minimizedExists = false;

	wl_display *m_display = nullptr;
	wl_registry *m_registry = nullptr;
	// activateApp()이 좌석을 요구한다. Qt가 쓰는 연결과는 별개라 여기서도 받아둔다.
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

WindowList::WindowList(QObject *parent) : QObject(parent) {
	m_display = wl_display_connect(nullptr);
	if (m_display == nullptr) {
		qWarning("perennis-shell: cannot reach the compositor, no window list");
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
	// 이미 떠 있던 앱에 밑줄이 그어진다.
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

	refresh();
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

QStringList WindowList::runningApps() const {
	return m_runningApps;
}

QString WindowList::activeApp() const {
	return m_activeApp;
}

bool WindowList::minimizedExists() const {
	return m_minimizedExists;
}

bool WindowList::activateApp(const QString &appId) {
	if (appId.isEmpty() || m_seat == nullptr) {
		return false;
	}
	// 최소화된 창을 먼저 고른다. 그게 사용자가 볼 수 없는 창이다 — 첫 일치를
	// 그냥 쓰면, 한 창이 숨겨진 앱에서 매번 보이는 창만 앞으로 나와 숨은 창은
	// 영영 안 돌아온다 (파이어폭스 창 두 개일 때 이렇게 됐다).
	const Window *target = nullptr;
	for (const Window &window : m_windows) {
		if (window.appId != appId) {
			continue;
		}
		if (target == nullptr || window.minimized) {
			target = &window;
		}
	}
	if (target == nullptr) {
		return false;
	}
	zwlr_foreign_toplevel_handle_v1_activate(target->handle, m_seat);
	// 컴포지터가 상태를 되돌려 보내면 목록이 갱신된다. 여기서 지우지 않는다.
	wl_display_flush(m_display);
	return true;
}

void WindowList::minimizeApp(const QString &appId) {
	if (appId.isEmpty() || m_display == nullptr) {
		return;
	}
	for (const Window &window : m_windows) {
		if (window.appId == appId && !window.minimized) {
			// v1에는 상태 인자가 없다 — 숨기기와 되살리기가 별개 요청이다
			// (set_minimized/unset_minimized). 우리가 바인딩한 버전이 1이다.
			zwlr_foreign_toplevel_handle_v1_set_minimized(window.handle);
		}
	}
	wl_display_flush(m_display);
}

void WindowList::closeApp(const QString &appId) {
	if (appId.isEmpty() || m_display == nullptr) {
		return;
	}
	for (const Window &window : m_windows) {
		if (window.appId == appId) {
			zwlr_foreign_toplevel_handle_v1_close(window.handle);
		}
	}
	wl_display_flush(m_display);
}

void WindowList::hideOthers(const QString &appId) {
	if (appId.isEmpty() || m_display == nullptr) {
		return;
	}
	for (const Window &window : m_windows) {
		// app_id가 아직 안 온 창은 누구 것인지 알 수 없다 — 남길 앱의 것일 수도
		// 있으므로 건드리지 않는다.
		if (!window.appId.isEmpty() && window.appId != appId && !window.minimized) {
			zwlr_foreign_toplevel_handle_v1_set_minimized(window.handle);
		}
	}
	wl_display_flush(m_display);
}

void WindowList::showAll() {
	if (m_display == nullptr) {
		return;
	}
	for (const Window &window : m_windows) {
		if (window.minimized) {
			zwlr_foreign_toplevel_handle_v1_unset_minimized(window.handle);
		}
	}
	wl_display_flush(m_display);
}

void WindowList::refresh() {
	QStringList apps;
	QString activeApp;
	bool minimizedExists = false;
	for (const Window &window : m_windows) {
		// app_id가 아직 안 온 창은 빈 문자열이다. 그걸로 밑줄이 그어질 일은 없다.
		if (!window.appId.isEmpty()) {
			apps << window.appId;
		}
		if (window.activated) {
			activeApp = window.appId;
		}
		if (window.minimized) {
			minimizedExists = true;
		}
	}
	// 세 값이 다 같아야 아무것도 안 보낸다. runningApps만 보면 **활성 창만
	// 바뀌었을 때**(같은 앱의 다른 창으로 옮겨감) 상단바의 앱 이름이 안 바뀐다.
	if (apps == m_runningApps && activeApp == m_activeApp
			&& minimizedExists == m_minimizedExists) {
		return;
	}
	if (apps != m_runningApps) {
		m_runningApps = apps;
		emit runningAppsChanged();
	}
	if (activeApp != m_activeApp) {
		m_activeApp = activeApp;
		// M6 5단계의 확인 지점이다. 6단계에서 상단바가 이 값을 눈으로 보여주면
		// 이 줄은 지워도 된다.
		qInfo("perennis-shell: active app -> '%s'", qUtf8Printable(activeApp));
		emit activeAppChanged();
	}
	if (minimizedExists != m_minimizedExists) {
		m_minimizedExists = minimizedExists;
		emit minimizedExistsChanged();
	}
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
	window.activated = false;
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
	// 제목은 Dock이 쓰지 않는다. 리스너 자리는 채워야 해서 빈 채로 둔다.
	Q_UNUSED(data);
	Q_UNUSED(handle);
	Q_UNUSED(title);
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
		window.activated = false;
		for (int i = 0; i < count; i++) {
			if (states[i] == ZWLR_FOREIGN_TOPLEVEL_HANDLE_V1_STATE_MINIMIZED) {
				window.minimized = true;
			} else if (states[i] == ZWLR_FOREIGN_TOPLEVEL_HANDLE_V1_STATE_ACTIVATED) {
				window.activated = true;
			}
		}
		return;
	}
}

void WindowList::handleDoneCb(void *data, zwlr_foreign_toplevel_handle_v1 *handle) {
	Q_UNUSED(handle);
	static_cast<WindowList *>(data)->refresh();
}

void WindowList::handleClosedCb(void *data, zwlr_foreign_toplevel_handle_v1 *handle) {
	WindowList *self = static_cast<WindowList *>(data);
	self->removeToplevel(handle);
	self->refresh();
}

// dbusmenu의 layout은 재귀 구조다: (id, a{sv}, av). 자식이 자기와 같은 모양이라
// 이 함수가 자식을 위해 자기를 부른다. 1단계는 최상위 메뉴만 그리지만 깊이를
// 자르는 코드가 오히려 늘어나므로 들어온 모양 그대로 옮긴다.
static QVariantMap readMenuItem(const QDBusArgument &arg) {
	int id = 0;
	QVariantMap props;
	QVariantList children;

	arg.beginStructure();
	arg >> id >> props >> children;
	arg.endStructure();

	// av를 QVariantList로 받으면 struct 원소는 QDBusArgument를 담은 QVariant로
	// 온다 — 배열에서 struct를 바로 꺼내는 것보다 이쪽이 확실하다.
	QVariantList items;
	for (const QVariant &child : children) {
		items.append(readMenuItem(child.value<QDBusArgument>()));
	}

	// 라벨의 밑줄은 니모닉 표시다 ("_File"). 상단바는 니모닉을 안 쓰므로 지운다.
	QString label = props.value(QStringLiteral("label")).toString();
	label.remove(QLatin1Char('_'));

	QVariantMap item;
	item[QStringLiteral("id")] = id;
	item[QStringLiteral("label")] = label;
	// 없는 키와 false는 다르다 — 안 보내는 앱이면 항목은 살아 있어야 한다.
	item[QStringLiteral("enabled")] =
		props.contains(QStringLiteral("enabled"))
			? props.value(QStringLiteral("enabled")).toBool() : true;
	item[QStringLiteral("visible")] =
		props.contains(QStringLiteral("visible"))
			? props.value(QStringLiteral("visible")).toBool() : true;
	item[QStringLiteral("separator")] =
		props.value(QStringLiteral("type")).toString() == QLatin1String("separator");
	// 체크 표시. dbusmenu는 toggle-type("checkmark"/"radio"/없음)과 toggle-state
	// (0/1)로 알린다 — 둘 다 빠뜨리면 체크 항목이 그냥 보통 항목으로 보인다
	// (사용자 실측: 픽스처의 Checkable에 표시가 안 떴다).
	item[QStringLiteral("checked")] =
		props.value(QStringLiteral("toggle-state")).toInt() == 1;
	item[QStringLiteral("radio")] =
		props.value(QStringLiteral("toggle-type")).toString() == QLatin1String("radio");
	item[QStringLiteral("children")] = items;
	return item;
}

// 컴포지터가 알려주는 "지금 앞에 있는 창의 메뉴 주소".
//
// KDE appmenu 프로토콜에는 이벤트가 하나도 없어서, 컴포지터가 따로 광고하는
// perennis-appmenu-v1으로 받는다 (compositor/protocol/perennis-appmenu-v1.xml).
// 셸은 "누가 활성인가"를 스스로 판단하지 않는다 — 그 판단은 컴포지터가 하고
// 여기는 온 값을 그대로 받는다.
//
// 빈 문자열은 "메뉴 없음"이다. 포커스된 창이 없는 것과 주소를 아직 알리지 않은
// 것이 셸에게는 같은 일이라 선 위에서도 같다.
//
// 주소를 받은 다음은 D-Bus다: 그 주소의 com.canonical.dbusmenu에 GetLayout을
// 물어 메뉴를 가져오고, 항목을 누르면 Event(id, "clicked")를 보낸다.
class AppMenu : public QObject {
	Q_OBJECT
	// QML은 프로퍼티 읽기만 의존성으로 잡는다. 함수로 읽게 하면 주소가 바뀌어도
	// 화면이 안 바뀐다 (WindowList와 같은 이유).
	Q_PROPERTY(QString service READ service NOTIFY menuChanged)
	Q_PROPERTY(QString objectPath READ objectPath NOTIFY menuChanged)
	Q_PROPERTY(QVariantList menus READ menus NOTIFY menusChanged)
public:
	explicit AppMenu(QObject *parent = nullptr);
	~AppMenu() override;

	QString service() const { return m_service; }
	QString objectPath() const { return m_objectPath; }
	QVariantList menus() const { return m_menus; }

	// 항목 클릭을 앱에 알린다. 앱이 자기 메뉴를 처리하는 방식이 이것뿐이다 —
	// 컴포지터를 거치지 않고 D-Bus로 바로 간다.
	Q_INVOKABLE void click(int id);

	// 앱의 메뉴를 다시 읽는다. 셸은 메뉴를 열 때마다 이걸 부른다 (TopBar).
	//
	// 앱이 자기 항목을 바꾸는 것을 셸이 놓치기 때문이다. 전에는 주소가 바뀌거나
	// (포커스 이동) LayoutUpdated가 왔을 때만 다시 읽었는데, **체크 항목의 토글은
	// 둘 다 일으키지 않는다** — dbusmenu에는 그것만 알리는 별도 신호가 있다
	// (ItemsPropertiesUpdated). 그래서 체크 표시가 바탕화면을 눌렀다 돌아올
	// 때까지 안 나타났다 (사용자 실측).
	//
	// 신호를 하나 더 듣는 대신 열 때 다시 읽는다: 어떤 신호를 보내는 앱이든
	// 같은 결과가 되고, dbusmenu에서 원래 메뉴를 열 때 하도록 되어 있는 일이다.
	Q_INVOKABLE void refresh();

signals:
	void menuChanged();
	void menusChanged();

private slots:
	void refreshMenu();

private:
	void registryGlobal(uint32_t name, const char *interface, uint32_t version);
	void setMenus(const QVariantList &menus);

	static void registryGlobalCb(void *data, wl_registry *registry, uint32_t name,
		const char *interface, uint32_t version);
	static void registryGlobalRemoveCb(void *data, wl_registry *registry, uint32_t name);
	static void menuChangedCb(void *data, perennis_appmenu_v1 *handle,
		const char *serviceName, const char *objectPath);

	QString m_service;
	QString m_objectPath;
	// LayoutUpdated를 실제로 구독한 주소. m_service와 따로 두는 이유:
	// menuChangedCb가 m_service를 **먼저** 새 값으로 바꾸고 refreshMenu를 부르므로,
	// m_service로 해제하면 이미 새 주소를 조준해 아무것도 지우지 못한다 —
	// 앱을 전환할 때마다 이전 앱의 구독이 쌓였다.
	QString m_subscribedService;
	QString m_subscribedPath;
	QVariantList m_menus;

	wl_display *m_display = nullptr;
	wl_registry *m_registry = nullptr;
	perennis_appmenu_v1 *m_appmenu = nullptr;
	QSocketNotifier *m_notifier = nullptr;

	static const perennis_appmenu_v1_listener menuListener;
};

const perennis_appmenu_v1_listener AppMenu::menuListener = {
	.menu_changed = menuChangedCb,
};

AppMenu::AppMenu(QObject *parent) : QObject(parent) {
	m_display = wl_display_connect(nullptr);
	if (m_display == nullptr) {
		qWarning("perennis-shell: cannot reach the compositor, no menus");
		return;
	}

	m_registry = wl_display_get_registry(m_display);
	static const wl_registry_listener registryListener = {
		.global = registryGlobalCb,
		.global_remove = registryGlobalRemoveCb,
	};
	wl_registry_add_listener(m_registry, &registryListener, this);

	// WindowList와 달리 여기서는 roundtrip하지 않는다. 첫 roundtrip은
	// 컴포지터가 bind 직후 보내는 초기 menu_changed를 **연결하기 전에** 처리해
	// 버려서 그 값이 조용히 사라진다. flush만 하고 이벤트 루프가 받게 둔다.
	wl_display_flush(m_display);

	m_notifier = new QSocketNotifier(wl_display_get_fd(m_display),
		QSocketNotifier::Read, this);
	connect(m_notifier, &QSocketNotifier::activated, this,
		[this](QSocketDescriptor, QSocketNotifier::Type) {
			if (wl_display_dispatch(m_display) < 0) {
				m_notifier->setEnabled(false);
			}
		});
}

AppMenu::~AppMenu() {
	// QSocketNotifier가 먼저 죽어야 dispatch가 끊긴 fd를 건드리지 않는다.
	delete m_notifier;
	if (m_appmenu != nullptr) {
		perennis_appmenu_v1_destroy(m_appmenu);
	}
	if (m_registry != nullptr) {
		wl_registry_destroy(m_registry);
	}
	if (m_display != nullptr) {
		wl_display_disconnect(m_display);
	}
}

void AppMenu::registryGlobal(uint32_t name, const char *interface, uint32_t version) {
	Q_UNUSED(version);
	if (qstrcmp(interface, perennis_appmenu_v1_interface.name) == 0 && m_appmenu == nullptr) {
		m_appmenu = static_cast<perennis_appmenu_v1 *>(
			wl_registry_bind(m_registry, name, &perennis_appmenu_v1_interface, 1));
		perennis_appmenu_v1_add_listener(m_appmenu, &menuListener, this);
		// bind는 요청일 뿐이라 밀어내지 않으면 컴포지터에 닿지 않는다.
		// dispatch가 끝나도 wayland-client는 자동 flush하지 않고 **다음**
		// wl_display_dispatch 때 flush하는데, 그 dispatch는 fd가 readable일 때만
		// 돈다. 컴포지터는 이 프로토콜로 우리에게 아무것도 보내지 않으므로
		// (KDE appmenu에 이벤트가 없다) 그때가 오지 않아 요청이 큐에 갇힌다.
		// WindowList가 이 함정을 피해가는 건 생성자에서 roundtrip을 하기 때문이다.
		wl_display_flush(m_display);
		qWarning("perennis-shell: bound perennis_appmenu_v1");
	}
}

void AppMenu::registryGlobalCb(void *data, wl_registry *registry, uint32_t name,
		const char *interface, uint32_t version) {
	Q_UNUSED(registry);
	static_cast<AppMenu *>(data)->registryGlobal(name, interface, version);
}

void AppMenu::registryGlobalRemoveCb(void *data, wl_registry *registry, uint32_t name) {
	Q_UNUSED(data);
	Q_UNUSED(registry);
	Q_UNUSED(name);
}

void AppMenu::menuChangedCb(void *data, perennis_appmenu_v1 *handle,
		const char *serviceName, const char *objectPath) {
	Q_UNUSED(handle);
	AppMenu *self = static_cast<AppMenu *>(data);
	self->m_service = QString::fromUtf8(serviceName);
	self->m_objectPath = QString::fromUtf8(objectPath);
	// 진단용. 여기서 직접 남긴다 — 시그널에 기대면 컴포지터가 bind 직후
	// 보내는 첫 값을 연결 전에 받아 조용히 버릴 수 있다.
	qWarning("perennis-shell: menu -> service='%s' path='%s'", serviceName, objectPath);
	emit self->menuChanged();
	self->refreshMenu();
}

void AppMenu::setMenus(const QVariantList &menus) {
	m_menus = menus;
	emit menusChanged();
}

// 주소가 바뀔 때마다 메뉴를 다시 읽는다. 비동기로 부르는 이유는 앱이 멈춰 있을
// 때 동기 호출이 UI 스레드를 25초까지 잡아먹기 때문이다.
void AppMenu::refreshMenu() {
	// 앱이 바뀌었으니 이전 앱의 갱신 알림은 더 필요 없다. 해제는 **구독한
	// 주소**로 한다 — m_service는 이 함수에 오기 전에 이미 새 값이다.
	if (!m_subscribedService.isEmpty()) {
		QDBusConnection::sessionBus().disconnect(m_subscribedService,
			m_subscribedPath,
			QStringLiteral("com.canonical.dbusmenu"), QStringLiteral("LayoutUpdated"),
			this, SLOT(refreshMenu()));
		m_subscribedService.clear();
		m_subscribedPath.clear();
	}

	if (m_service.isEmpty() || m_objectPath.isEmpty()) {
		setMenus(QVariantList());
		return;
	}

	// 메뉴가 열려 있는 동안 항목이 바뀌는 앱이 있다 (최근 문서 목록 등).
	QDBusConnection::sessionBus().connect(m_service, m_objectPath,
		QStringLiteral("com.canonical.dbusmenu"), QStringLiteral("LayoutUpdated"),
		this, SLOT(refreshMenu()));
	m_subscribedService = m_service;
	m_subscribedPath = m_objectPath;

	QDBusInterface iface(m_service, m_objectPath,
		QStringLiteral("com.canonical.dbusmenu"), QDBusConnection::sessionBus());
	const QString requested = m_service;
	QDBusPendingCallWatcher *watcher =
		new QDBusPendingCallWatcher(iface.asyncCall(QStringLiteral("GetLayout"),
			0, -1, QStringList()), this);
	connect(watcher, &QDBusPendingCallWatcher::finished, this, [this, watcher, requested] {
		watcher->deleteLater();

		// 그 사이 주소가 또 바뀌었으면 이 응답은 이미 남의 것이다.
		if (requested != m_service) {
			return;
		}

		// QDBusPendingReply<..., QDBusArgument>로 받을 수 없다 — Qt는 리플라이
		// 타입을 `arg >> item`으로 읽는데 QDBusArgument에는 그 연산자가 없다.
		// 메시지에서 QVariant로 꺼내면 캐스트라서 문제가 없다.
		const QDBusMessage reply = watcher->reply();
		if (reply.type() == QDBusMessage::ErrorMessage) {
			qWarning("perennis-shell: GetLayout 실패: %s",
				qPrintable(reply.errorMessage()));
			setMenus(QVariantList());
			return;
		}

		const QVariantList args = reply.arguments();
		if (args.size() < 2) {
			qWarning("perennis-shell: GetLayout 응답이 이상하다 (%d개 인자)",
				static_cast<int>(args.size()));
			setMenus(QVariantList());
			return;
		}

		QVariantList root = readMenuItem(args.at(1).value<QDBusArgument>())
			.value(QStringLiteral("children")).toList();
		qWarning("perennis-shell: 메뉴 %d개", static_cast<int>(root.size()));
		setMenus(root);
	});
}

void AppMenu::refresh() {
	refreshMenu();
}

void AppMenu::click(int id) {
	if (m_service.isEmpty() || m_objectPath.isEmpty()) {
		return;
	}
	QDBusInterface iface(m_service, m_objectPath,
		QStringLiteral("com.canonical.dbusmenu"), QDBusConnection::sessionBus());
	// 데이터는 빈 int32를 보낸다 — libdbusmenu도 GTK도 이걸 기대하고, 값이
	// 필요한 앱은 자기 Event 구현에서 꺼내 쓴다.
	//
	// QVariant(0)을 그대로 넘기면 안 된다: 그러면 int32('i')가 실려 나가는데
	// dbusmenu의 Event는 네 번째 인자가 **variant('v')**다. Qt의 D-Bus 슬롯
	// 디스패치는 시그니처가 정확히 같아야 슬롯을 찾으므로 `Event(int, QString,
	// int, uint)`는 `Event(int, QString, QDBusVariant, uint)`에 걸리지 않는다 —
	// 앱에는 호출이 닿지만 "Could not find slot QDBusMenuAdaptor::Event"만 남고
	// 메뉴 항목이 아무 일도 하지 않는다 (kate 실측).
	//
	// fromValue로 한 번 더 감싸는 이유: asyncCall은 인자를 `QVariant(arg)`로
	// **직접 생성**하므로 QDBusVariant에는 그 생성자가 없어 컴파일되지 않는다
	// (qdbusabstractinterface.h:113). QVariant가 QDBusVariant를 담고 있으면
	// typeToSignature가 "v"를 돌려주고 마샬러가 variant로 쓴다.
	iface.asyncCall(QStringLiteral("Event"), id, QStringLiteral("clicked"),
		QVariant::fromValue(QDBusVariant(QVariant(0))), 0u);
}

// 셸이 컴포지터에게 보내는 요청 — 세션을 끝내라.
//
// 방향이 반대다: WindowList와 AppMenu는 컴포지터가 밀어주는 것을 받기만 하고,
// 여기는 요청만 보낸다. 그래서 이벤트도 리스너도 QSocketNotifier도 없고, 글로벌
// 목록을 받아오는 roundtrip 한 번이 전부다.
//
// 로그아웃이 여기 있어야 하는 이유: 컴포지터를 끝낼 수 있는 것은 컴포지터뿐이다.
// 셸이 할 수 있는 일은 프로세스를 죽이는 것(pkill)뿐인데 그러면 앱이 저장할 틈도
// 없이 연결이 끊긴다. 이 요청을 받으면 컴포지터가 창을 정중히 닫고 스스로 끝난다
// (compositor/protocol/perennis-session-v1.xml).
class Session : public QObject {
	Q_OBJECT
public:
	explicit Session(QObject *parent = nullptr);
	~Session() override;

	// 돌려주는 값이 없는 이유: 이 요청이 성공하면 컴포지터가 곧 끝나고, 셸도
	// 그때 함께 갈 곳을 잃는다. 성공 여부를 알려줄 상대가 남지 않는다.
	Q_INVOKABLE void logout();

private:
	void registryGlobal(uint32_t name, const char *interface, uint32_t version);

	static void registryGlobalCb(void *data, wl_registry *registry, uint32_t name,
		const char *interface, uint32_t version);
	static void registryGlobalRemoveCb(void *data, wl_registry *registry, uint32_t name);

	wl_display *m_display = nullptr;
	wl_registry *m_registry = nullptr;
	perennis_session_v1 *m_session = nullptr;
};

Session::Session(QObject *parent) : QObject(parent) {
	m_display = wl_display_connect(nullptr);
	if (m_display == nullptr) {
		qWarning("perennis-shell: cannot reach the compositor, no logout");
		return;
	}

	m_registry = wl_display_get_registry(m_display);
	static const wl_registry_listener registryListener = {
		.global = registryGlobalCb,
		.global_remove = registryGlobalRemoveCb,
	};
	wl_registry_add_listener(m_registry, &registryListener, this);

	// AppMenu와 달리 여기서는 roundtrip해도 안전하다: 이 프로토콜에는 이벤트가
	// 없어서 삼켜질 초깃값이 없고, bind는 요청일 뿐이라 roundtrip이 밀어낸다.
	// 이벤트를 받을 일이 없으니 QSocketNotifier도 두지 않는다.
	wl_display_roundtrip(m_display);
}

Session::~Session() {
	if (m_session != nullptr) {
		perennis_session_v1_destroy(m_session);
	}
	if (m_registry != nullptr) {
		wl_registry_destroy(m_registry);
	}
	if (m_display != nullptr) {
		wl_display_disconnect(m_display);
	}
}

void Session::registryGlobal(uint32_t name, const char *interface, uint32_t version) {
	Q_UNUSED(version);
	if (qstrcmp(interface, perennis_session_v1_interface.name) == 0 && m_session == nullptr) {
		m_session = static_cast<perennis_session_v1 *>(
			wl_registry_bind(m_registry, name, &perennis_session_v1_interface, 1));
	}
}

void Session::registryGlobalCb(void *data, wl_registry *registry, uint32_t name,
		const char *interface, uint32_t version) {
	Q_UNUSED(registry);
	static_cast<Session *>(data)->registryGlobal(name, interface, version);
}

void Session::registryGlobalRemoveCb(void *data, wl_registry *registry, uint32_t name) {
	Q_UNUSED(data);
	Q_UNUSED(registry);
	Q_UNUSED(name);
}

void Session::logout() {
	// 컴포지터가 이 인터페이스를 광고하지 않으면 아무 일도 일어나지 않는다.
	// 메뉴는 눌리는데 화면이 그대로면 원인을 찾을 데가 없으므로 여기서 알린다.
	if (m_session == nullptr) {
		qWarning("perennis-shell: no perennis_session_v1 — cannot log out");
		return;
	}
	perennis_session_v1_logout(m_session);
	// 요청은 밀어내야 컴포지터에 닿는다. 이 뒤로는 이벤트 루프가 돌지 않아도
	// 상관없다 — 받을 이벤트가 없다.
	wl_display_flush(m_display);
}

// 앱이 "이 데스크톱에는 글로벌 메뉴가 있다"고 판단하게 만드는 표식.
//
// Wayland에는 창의 메뉴가 어디 있는지 알려주는 표준이 없어서 KDE가
// org_kde_kwin_appmenu를 만들었고, 컴포지터가 그걸 구현한다. 그런데 Qt도 Firefox도
// 그 프로토콜만 보고 움직이지 않는다 — 둘 다 세션 버스에
// com.canonical.AppMenu.Registrar가 등록돼 있는지를 **먼저** 확인하고, 없으면
// 메뉴를 아예 내놓지 않는다:
//
//   Qt      QGenericUnixTheme::createPlatformMenuBar() → isDBusGlobalMenuAvailable()
//   Firefox DBusMenuBar::OnNameOwnerChanged() → 이름 소유자가 없으면 즉시 return
//           (그래서 appmenu의 create를 한 번도 보내지 않는다)
//
// 이 이름을 점유하는 것만으로 두 앱이 appmenu 프로토콜을 쓰기 시작한다. 주소
// 자체는 컴포지터가 set_address로 받아 셸에 밀어준다.
class AppMenuRegistrar : public QObject {
	Q_OBJECT
	Q_CLASSINFO("D-Bus Interface", "com.canonical.AppMenu.Registrar")
public:
	explicit AppMenuRegistrar(QObject *parent = nullptr) : QObject(parent) {
		QDBusConnection bus = QDBusConnection::sessionBus();
		if (!bus.isConnected()) {
			qWarning("perennis-shell: 세션 버스가 없다 — 앱이 메뉴를 내놓지 않는다");
			return;
		}
		const QString path = QStringLiteral("/com/canonical/AppMenu/Registrar");
		if (!bus.registerObject(path, this, QDBusConnection::ExportAllSlots)) {
			qWarning("perennis-shell: registrar 객체를 올리지 못했다 (%s)",
				qPrintable(path));
			return;
		}
		if (!bus.registerService(QStringLiteral("com.canonical.AppMenu.Registrar"))) {
			qWarning("perennis-shell: registrar 이름을 잡지 못했다 — 다른 셸이 점유 중?");
		}
	}

public slots:
	// Unity 스펙의 registrar. windowId는 X11 XID 기준이라 Wayland에서는 의미가
	// 없다 — 주소는 컴포지터가 따로 받는다. 여기서는 앱이 이름을 확인하고
	// 호출을 에러 없이 끝낼 수 있게 하는 것이 목적이다.
	void RegisterWindow(uint windowId, const QString &menuObjectPath) {
		qInfo("perennis-shell: registrar: RegisterWindow(%u, %s)", windowId,
			qPrintable(menuObjectPath));
	}

	void UnregisterWindow(uint windowId) {
		qInfo("perennis-shell: registrar: UnregisterWindow(%u)", windowId);
	}
};

int main(int argc, char *argv[]) {
	// QGuiApplication 생성 전에 호출해야 한다. 이래야 모든 창이
	// wlr-layer-shell surface가 된다. (layer-shell-qt QML 모듈은 이걸
	// 너무 늦게 호출해서 실패한다.)
	qputenv("QT_WAYLAND_SHELL_INTEGRATION", "layer-shell");

	QGuiApplication app(argc, argv);

	// 셸은 아이콘 테마를 고르지 않으므로 Qt는 hicolor까지만 본다. 앱이 직접
	// 설치한 아이콘(foot, firefox)은 거기서 찾아지지만 KDE 앱(kate)의 아이콘은
	// breeze에만 있다. breeze-icons가 없으면 그냥 못 찾고 글자로 떨어진다.
	QIcon::setFallbackThemeName(QStringLiteral("breeze"));

	// 저장소의 폰트를 시스템에 설치하지 않고 바로 쓴다. 이게 없으면 Theme.qml의
	// "Pretendard"가 안 잡혀 DejaVu Sans로 조용히 떨어진다 — 폰트를 ~/.local/share/fonts에
	// 복사하고 fc-cache를 돌리는 단계를 기계마다 되풀이할 이유가 없다.
	//
	// 셸 실행 파일 옆의 fonts/를 본다. 실행 파일이 저장소 밖에 있으면(설치본)
	// 경로가 없어 그냥 넘어가고, 그때는 시스템에 설치된 폰트를 쓴다.
	//
	// 여러 파일을 한 번에 등록하는 API는 Qt 6.12에 없다(addApplicationFontsFromDir는
	// 6.8에서 들어왔다가 빠졌다) — 직접 순회한다.
	{
		const QDir fontsDir(QCoreApplication::applicationDirPath()
			+ QStringLiteral("/../fonts"));
		const QStringList files = fontsDir.exists()
			? fontsDir.entryList({QStringLiteral("*.otf"), QStringLiteral("*.ttf")},
				QDir::Files)
			: QStringList();
		for (const QString &file : files) {
			QFontDatabase::addApplicationFont(fontsDir.filePath(file));
		}
		// 폰트를 못 찾으면 셸은 조용히 DejaVu Sans로 그린다. 눈으로는 "폰트가
		// 이상하다"로만 보이므로 여기서 알린다.
		if (files.isEmpty()) {
			qInfo("perennis-shell: %s 에 폰트 없음 — 시스템 폰트로 그린다",
				qPrintable(fontsDir.absolutePath()));
		}
	}

	Launcher launcher;
	WindowList windows;
	AppMenu appMenu;
	Session session;
	WindowMask windowMask;
	// 앱이 뜨기 전에 이름을 잡아둔다. Qt는 앱을 띄울 때 한 번만 확인하고,
	// 그때 없으면 다시 보지 않는다.
	AppMenuRegistrar appMenuRegistrar;

	QQmlApplicationEngine engine;
	// 엔진이 프로바이더를 가져간다 (수명 관리 포함).
	engine.addImageProvider(QStringLiteral("icon"), new IconProvider);
	engine.rootContext()->setContextProperty(QStringLiteral("launcher"), &launcher);
	engine.rootContext()->setContextProperty(QStringLiteral("windows"), &windows);
	engine.rootContext()->setContextProperty(QStringLiteral("windowMask"), &windowMask);
	engine.rootContext()->setContextProperty(QStringLiteral("appMenu"), &appMenu);
	engine.rootContext()->setContextProperty(QStringLiteral("session"), &session);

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
