#include <assert.h>
#include <drm_fourcc.h>
#include <getopt.h>
#include <linux/input-event-codes.h>
#include <stdbool.h>
#include <stdlib.h>
#include <stdio.h>
#include <string.h>
#include <time.h>
#include <unistd.h>
#include <wayland-server-core.h>
#include <wlr/backend.h>
#include <wlr/interfaces/wlr_buffer.h>
#include <wlr/render/allocator.h>
#include <wlr/render/wlr_renderer.h>
#include <wlr/types/wlr_cursor.h>
#include <wlr/types/wlr_compositor.h>
#include <wlr/types/wlr_data_device.h>
#include <wlr/types/wlr_foreign_toplevel_management_v1.h>
#include <wlr/types/wlr_fractional_scale_v1.h>
#include <wlr/types/wlr_input_device.h>
#include <wlr/types/wlr_keyboard.h>
#include <wlr/types/wlr_layer_shell_v1.h>
#include <wlr/types/wlr_output.h>
#include <wlr/types/wlr_output_layout.h>
#include <wlr/types/wlr_pointer.h>
/* scenefx가 scene API를 대체한다. 헤더가 wlroots와 같은 include guard를 쓰므로
 * 둘 다 넣으면 먼저 읽힌 쪽만 살아남는다 — 그래서 wlr/types/wlr_scene.h 대신
 * 이걸 하나만 넣는다. 반경·블러·그림자가 여기에만 있다. */
#include <scenefx/render/fx_renderer/fx_renderer.h>
#include <scenefx/types/wlr_scene.h>
#include <wlr/types/wlr_screencopy_v1.h>
#include <wlr/types/wlr_seat.h>
#include <wlr/types/wlr_subcompositor.h>
#include <wlr/types/wlr_viewporter.h>
#include <wlr/types/wlr_xcursor_manager.h>
#include <wlr/types/wlr_xdg_decoration_v1.h>
#include <wlr/types/wlr_xdg_output_v1.h>
#include <wlr/types/wlr_xdg_shell.h>
#include <wlr/util/log.h>
#include <xkbcommon/xkbcommon.h>

#include "appmenu-server-protocol.h"
#include "loading-star.h"
#include "perennis-appmenu-server-protocol.h"
#include "perennis-session-server-protocol.h"

/* For brevity's sake, struct members are annotated where they are used. */
enum perennis_cursor_mode {
	PERENNIS_CURSOR_PASSTHROUGH,
	PERENNIS_CURSOR_MOVE,
	PERENNIS_CURSOR_RESIZE,
};

struct perennis_server {
	struct wl_display *wl_display;
	struct wlr_backend *backend;
	struct wlr_renderer *renderer;
	struct wlr_allocator *allocator;
	struct wlr_scene *scene;
	struct wlr_scene_output_layout *scene_layout;
	struct wlr_scene_tree *toplevel_tree;
	/* One tree per layer-shell layer, indexed by enum wlr_layer_shell_v1_layer.
	 * They are siblings created bottom-up, so scene order — and therefore
	 * rendering order — follows the protocol's layer order. */
	struct wlr_scene_tree *layer_trees[4];
	/* 부팅 로딩화면. layer_trees[OVERLAY] 뒤에 만들어져 셸·창을 전부 덮고,
	 * 셸의 배경화면이 매핑되는 순간 꺼진다. 셸은 자기 자신이 뜨기 전의 검은
	 * 구간을 칠할 수 없어서 이 일은 컴포지터가 직접 한다. */
	struct wlr_scene_tree *loading_tree;
	/* ✦ 픽셀을 담은 버퍼. 출력마다 wlr_scene_buffer가 이걸 가리킨다.
	 * 만들지 못하면 NULL이고, 그때는 검정 배경만 뜬다. */
	struct wlr_buffer *loading_star_buffer;
	/* 진행 바의 알약 두 장 — 트랙색과 채움색. */
	struct wlr_buffer *loading_bar_track_buffer;
	struct wlr_buffer *loading_bar_fill_buffer;
	bool loading_visible;
	/* 셸의 배경화면이 이미 매핑됐는가. 최소 표시 시간이 다 되면 걷는다. */
	bool loading_bg_mapped;
	struct wl_event_source *loading_timeout;
	/* 진행 바를 채우는 타이머. 로딩화면이 걷히면 멈춘다. */
	struct wl_event_source *loading_anim;
	/* 로딩화면이 실제로 몇 ms 보였는지 재기 위한 시작 시각. */
	struct timespec loading_start;

	struct wlr_xdg_shell *xdg_shell;
	struct wl_listener new_xdg_toplevel;
	struct wl_listener new_xdg_popup;
	struct wl_listener new_decoration;
	struct wlr_xdg_decoration_manager_v1 *decoration_manager;
	struct wl_list toplevels;
	/* Appmenu objects, whether or not their window exists yet — see
	 * appmenu_bind_toplevel. Separate from `toplevels` because such an object
	 * is created before its window and can outlive it. */
	struct wl_list appmenus;
	/* Shells listening for the focused window's menu address. Usually one. */
	struct wl_list appmenu_shells;

	/* Publishes the window list to the shell (Dock), and is the only way a
	 * minimized window can be brought back with the mouse. */
	struct wlr_foreign_toplevel_manager_v1 *foreign_toplevels;

	struct wlr_layer_shell_v1 *layer_shell;
	struct wl_listener new_layer_surface;
	struct wl_list layer_surfaces;

	struct wlr_cursor *cursor;
	struct wlr_xcursor_manager *cursor_mgr;
	struct wl_listener cursor_motion;
	struct wl_listener cursor_motion_absolute;
	struct wl_listener cursor_button;
	struct wl_listener cursor_axis;
	struct wl_listener cursor_frame;

	struct wlr_seat *seat;
	struct wl_listener new_input;
	struct wl_listener request_cursor;
	struct wl_listener pointer_focus_change;
	struct wl_listener request_set_selection;
	struct wl_list keyboards;
	enum perennis_cursor_mode cursor_mode;
	struct perennis_toplevel *grabbed_toplevel;
	double grab_x, grab_y;
	struct wlr_box grab_geobox;
	uint32_t resize_edges;
	/* Set while a button press landed on a titlebar, so the matching release
	 * is swallowed too — the client must never see half of a click. */
	bool titlebar_grab;

	struct wlr_output_layout *output_layout;
	struct wl_list outputs;
	struct wl_listener new_output;

	/* All running animations, and the one timer that drives them. */
	struct wl_list anims;
	struct wl_event_source *anim_timer;

	/* A logout is in flight: every window has been asked to close. The session
	 * ends when they are gone, or when logout_timer gives up on them. */
	bool logout_pending;
	struct wl_event_source *logout_timer;
};

struct perennis_layer_surface {
	struct perennis_server *server;
	struct wlr_layer_surface_v1 *layer_surface;
	struct wlr_scene_layer_surface_v1 *scene;
	struct wl_list link;

	struct wl_listener surface_commit;
	struct wl_listener map;
	struct wl_listener unmap;
	struct wl_listener destroy;
};

struct perennis_output {
	struct wl_list link;
	struct perennis_server *server;
	struct wlr_output *wlr_output;
	struct wl_listener frame;
	struct wl_listener request_state;
	struct wl_listener destroy;
	/* 로딩화면에서 이 출력 몫의 검정 배경과 ✦. loading_tree 아래에 산다. */
	struct wlr_scene_rect *loading_bg;
	struct wlr_scene_buffer *loading_star;
	/* ✦ 아래의 진행 바. 트랙은 알약 전체를 그리고, fill은 같은 알약을
	 * 왼쪽부터 잘라 그린다 — 그래서 오른쪽 끝이 각진 채로 자란다. */
	struct wlr_scene_buffer *loading_bar_track;
	struct wlr_scene_buffer *loading_bar_fill;
};

/* output_request_state가 output_frame보다 먼저 정의돼 있어서 미리 알린다. */
static void loading_output_update(struct perennis_output *output);

struct perennis_toplevel {
	struct wl_list link;
	struct perennis_server *server;
	struct wlr_xdg_toplevel *xdg_toplevel;
	/* `scene_tree` is the whole window: the titlebar and the client surface
	 * side by side. Moving, raising and hiding all act on it. */
	struct wlr_scene_tree *scene_tree;
	/* The client surface alone, offset down by `titlebar_height` inside the
	 * window. Popups are parented here. */
	struct wlr_scene_tree *surface_tree;
	/* Titlebar nodes; created for every window but only enabled for windows
	 * we decorate. `titlebar_height` is what the rest of the code reads. */
	struct wlr_scene_tree *titlebar;
	struct wlr_scene_rect *titlebar_bar;
	int titlebar_height; /* 0 when the client draws its own decorations */
	/* The node holding the client's pixels, once it has committed a buffer.
	 * Rounded corners are a property of the buffer itself, so this is where
	 * they go. It lives as long as the surface tree, which lives as long as
	 * the toplevel, so caching it is safe. */
	struct wlr_scene_buffer *surface_buffer;
	/* The radius currently applied to the nodes above. 0 is also the default
	 * for a fresh scene node, so a zeroed struct means "nothing to do yet". */
	int corner_radius;
	/* The surface's top radius, 0 when our titlebar carries the top curve. */
	int corner_top;
	/* 진단용 (임시). 마지막으로 덤프한 노드 수와 최대화 상태 — 이게 그대로면
	 * 씬이 안 바뀐 것이므로 다시 찍지 않는다. */
	int debug_node_count;
	bool debug_maximized;
	bool maximized;
	struct wlr_box saved; /* geometry to restore when unmaximizing */
	bool minimized;
	/* On server->toplevels. Set in xdg_toplevel_map, cleared in unmap.
	 * The list cannot be used as its own witness: a window that has never
	 * mapped has a zeroed `link`, and reordering a link that is not on a list
	 * dereferences NULL. */
	bool mapped;
	/* Sliding into place after opening, or into/out of the dock when minimized.
	 * The frame timer in the server drives every animation from `server->anims`. */
	struct perennis_anim *anim;
	/* The shell's view of this window. wlroots only carries the state around;
	 * every field it holds is put there by us. */
	struct wlr_foreign_toplevel_handle_v1 *handle;
	struct wl_listener map;
	struct wl_listener unmap;
	struct wl_listener commit;
	struct wl_listener destroy;
	struct wl_listener request_move;
	struct wl_listener request_resize;
	struct wl_listener request_maximize;
	struct wl_listener request_minimize;
	struct wl_listener request_fullscreen;
	struct wl_listener foreign_activate;
	struct wl_listener foreign_close;
	struct wl_listener foreign_minimize;
	struct wl_listener foreign_maximize;
	struct wl_listener set_title;
	struct wl_listener set_app_id;
	/* Where this window's menu lives on the session bus, if the client has told
	 * us. NULL until set_address arrives. Owned by the compositor. */
	struct perennis_appmenu *appmenu;
};

struct perennis_popup {
	struct wlr_xdg_popup *xdg_popup;
	struct wl_listener commit;
	struct wl_listener destroy;
};

/* One per window the client told us about over the appmenu protocol. Held on the
 * toplevel because the address only means anything paired with a window: the
 * shell asks "what are the menus of the window in front", not "who is on D-Bus".
 *
 * `service`/`path` stay empty between create() and set_address() — the client
 * creates the object first and names the address second, and may never name one
 * at all (Firefox does this while its menu is still being built). */
struct perennis_appmenu {
	struct wl_resource *resource;
	/* Needed to tell the shells about a new address even before this object
	 * has been paired with its window. */
	struct perennis_server *server;
	struct perennis_toplevel *toplevel;
	/* The surface we were created for. Kept only to know whether this object is
	 * still about this toplevel — see appmenu_surface_destroy. */
	struct wlr_surface *surface;
	char *service;
	char *path;
	/* In server->appmenus, so a window that appears later can find us. */
	struct wl_list link;
	struct wl_listener surface_destroy;
};

/* Server-side decoration metrics, in logical pixels. The bar height matches the
 * shell's top bar height token (shell/Theme.qml theme.barHeight) so the two line
 * up visually. 22 is what macOS Mojave measures at 1x; change both together. */
#define TITLEBAR_H 22
#define TITLEBAR_BTN 12
#define TITLEBAR_BTN_GAP 8
/* macOS 트래픽 라이트는 창 가장자리에서 왼쪽 9·위 6에 놓인다
 * (new-ref-11-2/only-finder.png 실측: 창 테두리 x=574 → 빨강 583,
 * 창 위 y=158 → 버튼 위 164). 우리 창에는 1px 테두리가 없으므로 같은
 * 값이 곧 눈에 보이는 가장자리로부터의 거리다. 높이는 22라 위 6·아래 4로
 * 살짝 치우치는데, 레퍼런스도 테두리를 빼고 세면 5/5라 이 1px은 테두리 몫이다. */
#define TITLEBAR_BTN_TOP 6
#define TITLEBAR_BTN_MARGIN 9

/* 창 모서리 반경. 레퍼런스(new-ref-11-2/only-finder.png, 1920x1080 1x)의
 * Finder 창 왼쪽 위 모서리를 행마다 스캔해 얻은 값이다: 왼쪽 끝에서 안쪽으로
 * 0·2·1·1·0px 들어간 곡선. 트래픽 라이트 지름이 12px로 우리 TITLEBAR_BTN과
 * 같아서 이 이미지는 1x가 맞고, 곡선은 r≈6에 맞는다. */
#define WINDOW_RADIUS 6

/* One xdg-decoration object, i.e. one client's answer to "who draws the title
 * bar?". We keep our own struct only to own the listeners. */
struct perennis_decoration {
	struct wlr_xdg_toplevel_decoration_v1 *decoration;
	bool mode_sent;      /* has the client been told server-side yet? */
	struct wl_listener request_mode;
	struct wl_listener destroy;
};

static const float titlebar_color[4] = {0.11f, 0.11f, 0.13f, 1.0f};
/* Traffic lights, left to right: close, minimize, maximize. Values are the
 * reference's pixel colors (new-ref-11-2/only-finder.png: 252,80,82 / 254,198,50
 * / 56,215,68) divided by 255. */
static const float titlebar_button_colors[3][4] = {
	{0.988f, 0.314f, 0.322f, 1.0f},
	{0.996f, 0.776f, 0.196f, 1.0f},
	{0.220f, 0.843f, 0.267f, 1.0f},
};

static int titlebar_button_x(int index) {
	return TITLEBAR_BTN_MARGIN + index * (TITLEBAR_BTN + TITLEBAR_BTN_GAP);
}

struct perennis_keyboard {
	struct wl_list link;
	struct perennis_server *server;
	struct wlr_keyboard *wlr_keyboard;

	struct wl_listener modifiers;
	struct wl_listener key;
	struct wl_listener destroy;
};

static void toplevel_set_maximized(struct perennis_toplevel *toplevel,
		bool maximized);
static void toplevel_set_minimized(struct perennis_toplevel *toplevel,
		bool minimized);
static void begin_interactive(struct perennis_toplevel *toplevel,
		enum perennis_cursor_mode mode, uint32_t edges);
static struct perennis_decoration *decoration_for(struct perennis_server *server,
		struct wlr_xdg_toplevel *xdg_toplevel);
static void decoration_apply_mode(struct perennis_decoration *decoration);
static struct perennis_toplevel *toplevel_from_xdg(
		struct wlr_xdg_toplevel *xdg_toplevel);
/* Called where a window leaves server->toplevels — see the definition. */
static void session_logout_check(struct perennis_server *server);

/* Window animations: a short vertical slide, nothing else.
 *
 * There is no fade: wlr_scene_rect has no opacity (only buffers do), so fading a
 * window would leave its titlebar behind and look broken. Sliding moves the
 * whole scene tree, titlebar included.
 *
 * Every animation is a function of time, not of frame count — the compositor may
 * render slower than the timer ticks (especially here, with no GPU), and
 * integrating per frame would make the duration depend on load. */
#define ANIM_MS 150
#define ANIM_TICK_MS 16
/* How far below its resting place a window starts, and how far towards the dock
 * it slides when minimized. */
#define ANIM_SLIDE_PX 24

/* How long a logging-out window gets to close itself before we stop waiting.
 * Not a grace period for a human: an application that asks "are you sure?" will
 * not be answered in any timeout worth waiting for. The point is only that the
 * session cannot hang forever on a window that ignores the close request. */
#define LOGOUT_TIMEOUT_MS 5000

struct perennis_anim;

static void anim_cancel(struct perennis_toplevel *toplevel);
static void anim_start(struct perennis_toplevel *toplevel, int to_x, int to_y,
		bool hide_at_end);

/* Defined with the appmenu code, but the focus changes here are what the shell
 * needs to hear about — the menu bar follows keyboard focus. Pairing is here for
 * the same reason: focus is what puts a window on server->toplevels. */
static void appmenu_notify_active(struct perennis_server *server);
static void appmenu_bind_window(struct perennis_toplevel *toplevel);

static void focus_toplevel(struct perennis_toplevel *toplevel) {
	/* Note: this function only deals with keyboard focus. */
	if (toplevel == NULL) {
		return;
	}
	/* Focusing a minimized window is how it comes back: there is no taskbar
	 * to click, so Alt+F2 cycling through `toplevels` is the restore gesture. */
	if (toplevel->minimized) {
		toplevel_set_minimized(toplevel, false);
	}
	struct perennis_server *server = toplevel->server;
	struct wlr_seat *seat = server->seat;
	struct wlr_surface *prev_surface = seat->keyboard_state.focused_surface;
	struct wlr_surface *surface = toplevel->xdg_toplevel->base->surface;
	if (prev_surface == surface) {
		/* Don't re-focus an already focused surface. */
		return;
	}
	if (prev_surface) {
		/*
		 * Deactivate the previously focused surface. This lets the client know
		 * it no longer has focus and the client will repaint accordingly, e.g.
		 * stop displaying a caret.
		 */
		struct wlr_xdg_toplevel *prev_toplevel =
			wlr_xdg_toplevel_try_from_wlr_surface(prev_surface);
		if (prev_toplevel != NULL) {
			wlr_xdg_toplevel_set_activated(prev_toplevel, false);
			struct perennis_toplevel *prev = toplevel_from_xdg(prev_toplevel);
			if (prev != NULL && prev->handle != NULL) {
				wlr_foreign_toplevel_handle_v1_set_activated(prev->handle, false);
			}
		}
	}
	struct wlr_keyboard *keyboard = wlr_seat_get_keyboard(seat);
	/* Move the toplevel to the front */
	wlr_scene_node_raise_to_top(&toplevel->scene_tree->node);
	/* Only reorder a window that is on the list. The shell gets a window's
	 * foreign handle at creation, one step before map, and its app_id with it
	 * — so a click on the Dock icon of an app that is still starting arrives
	 * here while the window is not on the list yet. It will land on the list
	 * (and be focused) when it maps. */
	if (toplevel->mapped) {
		wl_list_remove(&toplevel->link);
		wl_list_insert(&server->toplevels, &toplevel->link);
	}
	/* Activate the new surface */
	wlr_xdg_toplevel_set_activated(toplevel->xdg_toplevel, true);
	if (toplevel->handle != NULL) {
		wlr_foreign_toplevel_handle_v1_set_activated(toplevel->handle, true);
	}
	/*
	 * Tell the seat to have the keyboard enter this surface. wlroots will keep
	 * track of this and automatically send key events to the appropriate
	 * clients without additional work on your part.
	 */
	if (keyboard != NULL) {
		wlr_seat_keyboard_notify_enter(seat, surface,
			keyboard->keycodes, keyboard->num_keycodes, &keyboard->modifiers);
	}
	appmenu_bind_window(toplevel);
	appmenu_notify_active(server);
}

/* 앞에 아무 창도 없게 만든다 — 바탕화면을 눌렀을 때, 창이 닫혔을 때, 마지막
 * 창을 최소화했을 때다.
 *
 * macOS에서 바탕화면을 누르면 파인더가 앞으로 나오고 메뉴바가 파인더의 메뉴로
 * 바뀐다. 우리 셸은 그 자리에 자기 메뉴를 드는데(앞 창이 없으면 빈 주소를 받는다),
 * 컴포지터가 포커스를 놓지 않으면 그 상태가 영영 오지 않는다 — 전에는 바탕화면을
 * 눌러도 앞 창이 계속 포커스를 쥐고 있어서 메뉴가 그대로였다 (사용자 실측).
 *
 * 이 셋을 한 함수로 모은 이유: 놓는 일은 늘 "비활성으로 표시 + 키보드 포커스
 * 비우기 + 셸에 알리기" 세 가지인데, 손으로 적으면 마지막 것을 빠뜨린다.
 * 창이 닫힐 때가 그랬다 — 파이어폭스를 X로 닫으면 그 메뉴가 메뉴바에 그대로
 * 남았다 (사용자 실측).
 *
 * focus_toplevel()로는 안 된다: 그 함수는 NULL을 받으면 아무 일도 하지 않는다. */
static void unfocus_toplevel(struct perennis_server *server) {
	struct wlr_seat *seat = server->seat;
	struct wlr_surface *prev_surface = seat->keyboard_state.focused_surface;
	if (prev_surface != NULL) {
		struct wlr_xdg_toplevel *prev_toplevel =
			wlr_xdg_toplevel_try_from_wlr_surface(prev_surface);
		if (prev_toplevel != NULL) {
			/* 창은 살아 있고 자리도 그대로다 — "비활성"으로만 알린다. */
			wlr_xdg_toplevel_set_activated(prev_toplevel, false);
			struct perennis_toplevel *prev = toplevel_from_xdg(prev_toplevel);
			if (prev != NULL && prev->handle != NULL) {
				wlr_foreign_toplevel_handle_v1_set_activated(prev->handle, false);
			}
		}
		wlr_seat_keyboard_notify_clear_focus(seat);
	}
	/* 포커스가 이미 비어 있어도 알린다. 이 함수를 부르는 뜻이 "이제 앞에
	 * 아무것도 없다"를 셸에 반영하는 것인데, 창이 방금 닫힌 경우에는 키보드
	 * 포커스가 이미 비어 있어서(표면이 사라지면 wlroots가 비운다) 여기서
	 * 돌아가 버리면 셸이 방금 닫힌 창의 메뉴를 그대로 들고 있게 된다.
	 * 그 상태에서는 바탕화면을 눌러도 이 함수가 또 돌아가므로 영영 안 바뀐다
	 * (사용자 실측: 파이어폭스를 X로 닫으면 메뉴가 그대로 남았다). */
	appmenu_notify_active(server);
}

static void focus_layer_surface(struct perennis_layer_surface *layer_surface) {
	/* Keyboard focus for a layer surface (top bar search, launcher, ...). */
	struct wlr_seat *seat = layer_surface->server->seat;
	struct wlr_surface *surface = layer_surface->layer_surface->surface;
	struct wlr_surface *prev_surface = seat->keyboard_state.focused_surface;
	if (prev_surface == surface) {
		return;
	}
	if (prev_surface != NULL) {
		struct wlr_xdg_toplevel *prev_toplevel =
			wlr_xdg_toplevel_try_from_wlr_surface(prev_surface);
		if (prev_toplevel != NULL) {
			wlr_xdg_toplevel_set_activated(prev_toplevel, false);
			/* 이 한 줄이 세 번째 사본에서 빠져 있었다 (focus_toplevel·
			 * unfocus_toplevel과 같은 일을 손으로 세 번 적은 자리다).
			 * 셸이 activated를 읽기 시작하면 드러난다 — 상단바로 포커스가
			 * 가도 독 아이콘의 하이라이트가 남는다. */
			struct perennis_toplevel *prev = toplevel_from_xdg(prev_toplevel);
			if (prev != NULL && prev->handle != NULL) {
				wlr_foreign_toplevel_handle_v1_set_activated(prev->handle, false);
			}
		}
	}
	struct wlr_keyboard *keyboard = wlr_seat_get_keyboard(seat);
	if (keyboard != NULL) {
		wlr_seat_keyboard_notify_enter(seat, surface,
			keyboard->keycodes, keyboard->num_keycodes, &keyboard->modifiers);
	}
	/* A layer surface takes the keyboard, so no window is focused any more and
	 * the menu bar has nothing to show. */
	appmenu_notify_active(layer_surface->server);
}

static void keyboard_handle_modifiers(
		struct wl_listener *listener, void *data) {
	/* This event is raised when a modifier key, such as shift or alt, is
	 * pressed. We simply communicate this to the client. */
	struct perennis_keyboard *keyboard =
		wl_container_of(listener, keyboard, modifiers);
	/*
	 * A seat can only have one keyboard, but this is a limitation of the
	 * Wayland protocol - not wlroots. We assign all connected keyboards to the
	 * same seat. You can swap out the underlying wlr_keyboard like this and
	 * wlr_seat handles this transparently.
	 */
	wlr_seat_set_keyboard(keyboard->server->seat, keyboard->wlr_keyboard);
	/* Send modifiers to the client. */
	wlr_seat_keyboard_notify_modifiers(keyboard->server->seat,
		&keyboard->wlr_keyboard->modifiers);
}

/* The toplevel the keyboard is currently focused on, if any. */
static struct perennis_toplevel *focused_toplevel(struct perennis_server *server) {
	struct wlr_surface *surface = server->seat->keyboard_state.focused_surface;
	struct perennis_toplevel *toplevel;
	wl_list_for_each(toplevel, &server->toplevels, link) {
		if (toplevel->xdg_toplevel->base->surface == surface) {
			return toplevel;
		}
	}
	return NULL;
}

static bool handle_keybinding(struct perennis_server *server, xkb_keysym_t sym) {
	/*
	 * Here we handle compositor keybindings. This is when the compositor is
	 * processing keys, rather than passing them on to the client for its own
	 * processing.
	 *
	 * This function assumes Alt is held down.
	 */
	switch (sym) {
	case XKB_KEY_Escape:
		wl_display_terminate(server->wl_display);
		break;
	case XKB_KEY_F2:
		/* Cycle to the next toplevel. Focus restores a minimized window, so
		 * with a single hidden window this is the only way back — hence no
		 * plain `length < 2` bail-out. (Not F1: the test VM is driven through
		 * the Proxmox console, whose host eats Alt+F1 before the VM sees it.) */
		if (wl_list_empty(&server->toplevels)) {
			break;
		}
		struct perennis_toplevel *next_toplevel =
			wl_container_of(server->toplevels.prev, next_toplevel, link);
		if (next_toplevel == focused_toplevel(server) && !next_toplevel->minimized) {
			break;
		}
		focus_toplevel(next_toplevel);
		break;
	case XKB_KEY_F9:
		/* Minimize the focused window (Alt+F2 brings it back) */
		struct perennis_toplevel *target = focused_toplevel(server);
		if (target != NULL) {
			toplevel_set_minimized(target, true);
		}
		break;
	case XKB_KEY_F10:
		/* Toggle maximize on the focused window */
		struct perennis_toplevel *focused = focused_toplevel(server);
		if (focused != NULL) {
			toplevel_set_maximized(focused, !focused->maximized);
		}
		break;
	default:
		return false;
	}
	return true;
}

static void keyboard_handle_key(
		struct wl_listener *listener, void *data) {
	/* This event is raised when a key is pressed or released. */
	struct perennis_keyboard *keyboard =
		wl_container_of(listener, keyboard, key);
	struct perennis_server *server = keyboard->server;
	struct wlr_keyboard_key_event *event = data;
	struct wlr_seat *seat = server->seat;

	/* Translate libinput keycode -> xkbcommon */
	uint32_t keycode = event->keycode + 8;
	/* Get a list of keysyms based on the keymap for this keyboard */
	const xkb_keysym_t *syms;
	int nsyms = xkb_state_key_get_syms(
			keyboard->wlr_keyboard->xkb_state, keycode, &syms);

	bool handled = false;
	uint32_t modifiers = wlr_keyboard_get_modifiers(keyboard->wlr_keyboard);
	if ((modifiers & WLR_MODIFIER_ALT) &&
			event->state == WL_KEYBOARD_KEY_STATE_PRESSED) {
		/* If alt is held down and this button was _pressed_, we attempt to
		 * process it as a compositor keybinding. */
		for (int i = 0; i < nsyms; i++) {
			handled = handle_keybinding(server, syms[i]);
		}
	}

	if (!handled) {
		/* Otherwise, we pass it along to the client. */
		wlr_seat_set_keyboard(seat, keyboard->wlr_keyboard);
		wlr_seat_keyboard_notify_key(seat, event->time_msec,
			event->keycode, event->state);
	}
}

static void keyboard_handle_destroy(struct wl_listener *listener, void *data) {
	/* This event is raised by the keyboard base wlr_input_device to signal
	 * the destruction of the wlr_keyboard. It will no longer receive events
	 * and should be destroyed.
	 */
	struct perennis_keyboard *keyboard =
		wl_container_of(listener, keyboard, destroy);
	wl_list_remove(&keyboard->modifiers.link);
	wl_list_remove(&keyboard->key.link);
	wl_list_remove(&keyboard->destroy.link);
	wl_list_remove(&keyboard->link);
	free(keyboard);
}

static void server_new_keyboard(struct perennis_server *server,
		struct wlr_input_device *device) {
	struct wlr_keyboard *wlr_keyboard = wlr_keyboard_from_input_device(device);

	struct perennis_keyboard *keyboard = calloc(1, sizeof(*keyboard));
	keyboard->server = server;
	keyboard->wlr_keyboard = wlr_keyboard;

	/* We need to prepare an XKB keymap and assign it to the keyboard. This
	 * assumes the defaults (e.g. layout = "us"). */
	struct xkb_context *context = xkb_context_new(XKB_CONTEXT_NO_FLAGS);
	struct xkb_keymap *keymap = xkb_keymap_new_from_names(context, NULL,
		XKB_KEYMAP_COMPILE_NO_FLAGS);

	wlr_keyboard_set_keymap(wlr_keyboard, keymap);
	xkb_keymap_unref(keymap);
	xkb_context_unref(context);
	wlr_keyboard_set_repeat_info(wlr_keyboard, 25, 600);

	/* Here we set up listeners for keyboard events. */
	keyboard->modifiers.notify = keyboard_handle_modifiers;
	wl_signal_add(&wlr_keyboard->events.modifiers, &keyboard->modifiers);
	keyboard->key.notify = keyboard_handle_key;
	wl_signal_add(&wlr_keyboard->events.key, &keyboard->key);
	keyboard->destroy.notify = keyboard_handle_destroy;
	wl_signal_add(&device->events.destroy, &keyboard->destroy);

	wlr_seat_set_keyboard(server->seat, keyboard->wlr_keyboard);

	/* And add the keyboard to our list of keyboards */
	wl_list_insert(&server->keyboards, &keyboard->link);
}

static void server_new_pointer(struct perennis_server *server,
		struct wlr_input_device *device) {
	/* We don't do anything special with pointers. All of our pointer handling
	 * is proxied through wlr_cursor. On another compositor, you might take this
	 * opportunity to do libinput configuration on the device to set
	 * acceleration, etc. */
	wlr_cursor_attach_input_device(server->cursor, device);
}

static void server_new_input(struct wl_listener *listener, void *data) {
	/* This event is raised by the backend when a new input device becomes
	 * available. */
	struct perennis_server *server =
		wl_container_of(listener, server, new_input);
	struct wlr_input_device *device = data;
	switch (device->type) {
	case WLR_INPUT_DEVICE_KEYBOARD:
		server_new_keyboard(server, device);
		break;
	case WLR_INPUT_DEVICE_POINTER:
		server_new_pointer(server, device);
		break;
	default:
		break;
	}
	/* We need to let the wlr_seat know what our capabilities are, which is
	 * communiciated to the client. In Perennis we always have a cursor, even if
	 * there are no pointer devices, so we always include that capability. */
	uint32_t caps = WL_SEAT_CAPABILITY_POINTER;
	if (!wl_list_empty(&server->keyboards)) {
		caps |= WL_SEAT_CAPABILITY_KEYBOARD;
	}
	wlr_seat_set_capabilities(server->seat, caps);
}

static void seat_request_cursor(struct wl_listener *listener, void *data) {
	struct perennis_server *server = wl_container_of(
			listener, server, request_cursor);
	/* This event is raised by the seat when a client provides a cursor image */
	struct wlr_seat_pointer_request_set_cursor_event *event = data;
	struct wlr_seat_client *focused_client =
		server->seat->pointer_state.focused_client;
	/* This can be sent by any client, so we check to make sure this one is
	 * actually has pointer focus first. */
	if (focused_client == event->seat_client) {
		/* Once we've vetted the client, we can tell the cursor to use the
		 * provided surface as the cursor image. It will set the hardware cursor
		 * on the output that it's currently on and continue to do so as the
		 * cursor moves between outputs. */
		wlr_cursor_set_surface(server->cursor, event->surface,
				event->hotspot_x, event->hotspot_y);
	}
}

static void seat_pointer_focus_change(struct wl_listener *listener, void *data) {
	struct perennis_server *server = wl_container_of(
			listener, server, pointer_focus_change);
	/* This event is raised when the pointer focus is changed, including when the
	 * client is closed. We set the cursor image to its default if target surface
	 * is NULL */
	struct wlr_seat_pointer_focus_change_event *event = data;
	if (event->new_surface == NULL) {
		wlr_cursor_set_xcursor(server->cursor, server->cursor_mgr, "default");
	}
}

static void seat_request_set_selection(struct wl_listener *listener, void *data) {
	/* This event is raised by the seat when a client wants to set the selection,
	 * usually when the user copies something. wlroots allows compositors to
	 * ignore such requests if they so choose, but in perennis we always honor
	 */
	struct perennis_server *server = wl_container_of(
			listener, server, request_set_selection);
	struct wlr_seat_request_set_selection_event *event = data;
	wlr_seat_set_selection(server->seat, event->source, event->serial);
}

static struct perennis_toplevel *desktop_toplevel_at(
		struct perennis_server *server, double lx, double ly,
		struct wlr_surface **surface, double *sx, double *sy) {
	/* This returns the topmost node in the scene at the given layout coords.
	 * We only care about surface nodes as we are specifically looking for a
	 * surface in the surface tree of a perennis_toplevel. */
	struct wlr_scene_node *node = wlr_scene_node_at(
		&server->scene->tree.node, lx, ly, sx, sy);
	if (node == NULL || node->type != WLR_SCENE_NODE_BUFFER) {
		return NULL;
	}
	struct wlr_scene_buffer *scene_buffer = wlr_scene_buffer_from_node(node);
	struct wlr_scene_surface *scene_surface =
		wlr_scene_surface_try_from_buffer(scene_buffer);
	if (!scene_surface) {
		return NULL;
	}

	*surface = scene_surface->surface;
	/* Find the node corresponding to the perennis_toplevel at the root of this
	 * surface tree, it is the only one for which we set the data field. Layer
	 * surfaces have no such ancestor, so the walk can reach the root: return
	 * NULL in that case (the surface is still reported for pointer focus). */
	struct wlr_scene_tree *tree = node->parent;
	while (tree != NULL && tree->node.data == NULL) {
		tree = tree->node.parent;
	}
	return tree == NULL ? NULL : tree->node.data;
}

/* Which traffic light the x coordinate falls on: 0 close, 1 minimize,
 * 2 maximize, -1 the bar itself (which means "drag me"). */
static int titlebar_button_at(struct perennis_toplevel *toplevel, double lx) {
	int x = (int)lx - (int)toplevel->scene_tree->node.x;
	for (int i = 0; i < 3; i++) {
		if (x >= titlebar_button_x(i) && x < titlebar_button_x(i) + TITLEBAR_BTN) {
			return i;
		}
	}
	return -1;
}

/* How far inside the window an edge grabs, in logical pixels. */
#define RESIZE_GRIP 6

/* The whole window — titlebar included — in layout coords. This is what the
 * user sees and drags, not what the client thinks it owns. */
static struct wlr_box toplevel_window_box(struct perennis_toplevel *toplevel) {
	const struct wlr_scene_node *node = &toplevel->scene_tree->node;
	const struct wlr_box *geo = &toplevel->xdg_toplevel->base->geometry;
	return (struct wlr_box){
		.x = node->x,
		.y = node->y,
		.width = geo->width,
		.height = geo->height + toplevel->titlebar_height,
	};
}

/* The topmost window whose box contains the point, or NULL. */
static struct perennis_toplevel *toplevel_at_window(struct perennis_server *server,
		double lx, double ly) {
	struct perennis_toplevel *toplevel;
	wl_list_for_each(toplevel, &server->toplevels, link) {
		if (toplevel->minimized) {
			continue;
		}
		struct wlr_box box = toplevel_window_box(toplevel);
		if (wlr_box_contains_point(&box, lx, ly)) {
			return toplevel;
		}
	}
	return NULL;
}

/* Which window edges the point grabs. WLR_EDGE_NONE in the middle. */
static uint32_t toplevel_resize_edges(struct perennis_toplevel *toplevel,
		double lx, double ly) {
	struct wlr_box box = toplevel_window_box(toplevel);
	uint32_t edges = WLR_EDGE_NONE;
	if (lx < box.x + RESIZE_GRIP) {
		edges |= WLR_EDGE_LEFT;
	}
	if (lx >= box.x + box.width - RESIZE_GRIP) {
		edges |= WLR_EDGE_RIGHT;
	}
	if (ly < box.y + RESIZE_GRIP) {
		edges |= WLR_EDGE_TOP;
	}
	if (ly >= box.y + box.height - RESIZE_GRIP) {
		edges |= WLR_EDGE_BOTTOM;
	}
	return edges;
}

static const char *resize_cursor_name(uint32_t edges) {
	switch (edges) {
	case WLR_EDGE_TOP | WLR_EDGE_LEFT:
		return "top_left_corner";
	case WLR_EDGE_TOP | WLR_EDGE_RIGHT:
		return "top_right_corner";
	case WLR_EDGE_BOTTOM | WLR_EDGE_LEFT:
		return "bottom_left_corner";
	case WLR_EDGE_BOTTOM | WLR_EDGE_RIGHT:
		return "bottom_right_corner";
	case WLR_EDGE_TOP:
		return "top_side";
	case WLR_EDGE_BOTTOM:
		return "bottom_side";
	case WLR_EDGE_LEFT:
		return "left_side";
	case WLR_EDGE_RIGHT:
		return "right_side";
	default:
		return "default";
	}
}

static void reset_cursor_mode(struct perennis_server *server) {
	/* Reset the cursor mode to passthrough. */
	server->cursor_mode = PERENNIS_CURSOR_PASSTHROUGH;
	server->grabbed_toplevel = NULL;
}

static void process_cursor_move(struct perennis_server *server) {
	/* Move the grabbed toplevel to the new position. */
	struct perennis_toplevel *toplevel = server->grabbed_toplevel;
	wlr_scene_node_set_position(&toplevel->scene_tree->node,
		server->cursor->x - server->grab_x,
		server->cursor->y - server->grab_y);
}

static void process_cursor_resize(struct perennis_server *server) {
	/*
	 * Resizing the grabbed toplevel can be a little bit complicated, because we
	 * could be resizing from any corner or edge. This not only resizes the
	 * toplevel on one or two axes, but can also move the toplevel if you resize
	 * from the top or left edges (or top-left corner).
	 *
	 * Note that some shortcuts are taken here. In a more fleshed-out
	 * compositor, you'd wait for the client to prepare a buffer at the new
	 * size, then commit any movement that was prepared.
	 */
	struct perennis_toplevel *toplevel = server->grabbed_toplevel;
	double border_x = server->cursor->x - server->grab_x;
	double border_y = server->cursor->y - server->grab_y;
	int new_left = server->grab_geobox.x;
	int new_right = server->grab_geobox.x + server->grab_geobox.width;
	int new_top = server->grab_geobox.y;
	int new_bottom = server->grab_geobox.y + server->grab_geobox.height;

	if (server->resize_edges & WLR_EDGE_TOP) {
		new_top = border_y;
		if (new_top >= new_bottom) {
			new_top = new_bottom - 1;
		}
	} else if (server->resize_edges & WLR_EDGE_BOTTOM) {
		new_bottom = border_y;
		if (new_bottom <= new_top) {
			new_bottom = new_top + 1;
		}
	}
	if (server->resize_edges & WLR_EDGE_LEFT) {
		new_left = border_x;
		if (new_left >= new_right) {
			new_left = new_right - 1;
		}
	} else if (server->resize_edges & WLR_EDGE_RIGHT) {
		new_right = border_x;
		if (new_right <= new_left) {
			new_right = new_left + 1;
		}
	}

	struct wlr_box *geo_box = &toplevel->xdg_toplevel->base->geometry;
	wlr_scene_node_set_position(&toplevel->scene_tree->node,
		new_left - geo_box->x,
		new_top - geo_box->y - toplevel->titlebar_height);

	int new_width = new_right - new_left;
	int new_height = new_bottom - new_top;
	wlr_xdg_toplevel_set_size(toplevel->xdg_toplevel, new_width, new_height);
}

static void process_cursor_motion(struct perennis_server *server, uint32_t time) {
	/* If the mode is non-passthrough, delegate to those functions. */
	if (server->cursor_mode == PERENNIS_CURSOR_MOVE) {
		process_cursor_move(server);
		return;
	} else if (server->cursor_mode == PERENNIS_CURSOR_RESIZE) {
		process_cursor_resize(server);
		return;
	}

	/* Otherwise, find the toplevel under the pointer and send the event along. */
	double sx, sy;
	struct wlr_seat *seat = server->seat;
	struct wlr_surface *surface = NULL;
	struct perennis_toplevel *toplevel = desktop_toplevel_at(server,
			server->cursor->x, server->cursor->y, &surface, &sx, &sy);
	if (!toplevel) {
		/* If there's no toplevel under the cursor, set the cursor image to a
		 * default. This is what makes the cursor image appear when you move it
		 * around the screen, not over any toplevels. */
		wlr_cursor_set_xcursor(server->cursor, server->cursor_mgr, "default");
	}
	if (surface) {
		/*
		 * Send pointer enter and motion events.
		 *
		 * The enter event gives the surface "pointer focus", which is distinct
		 * from keyboard focus. You get pointer focus by moving the pointer over
		 * a window.
		 *
		 * Note that wlroots will avoid sending duplicate enter/motion events if
		 * the surface has already has pointer focus or if the client is already
		 * aware of the coordinates passed.
		 */
		wlr_seat_pointer_notify_enter(seat, surface, sx, sy);
		wlr_seat_pointer_notify_motion(seat, time, sx, sy);
	} else {
		/* Clear pointer focus so future button events and such are not sent to
		 * the last client to have the cursor over it. */
		wlr_seat_pointer_clear_focus(seat);
	}

	/* The edge grips and the titlebar are ours, so advertise them with a
	 * cursor. Done after the client has had its say, so ours wins — and only
	 * over regions the client does not own, so its own cursor survives. */
	struct perennis_toplevel *window = toplevel_at_window(server,
			server->cursor->x, server->cursor->y);
	if (window != NULL && window->titlebar_height != 0) {
		uint32_t edges = toplevel_resize_edges(window,
			server->cursor->x, server->cursor->y);
		bool on_titlebar = server->cursor->y <
			window->scene_tree->node.y + TITLEBAR_H;
		if (edges != WLR_EDGE_NONE || on_titlebar) {
			wlr_cursor_set_xcursor(server->cursor, server->cursor_mgr,
				resize_cursor_name(edges));
		}
	}
}

static void server_cursor_motion(struct wl_listener *listener, void *data) {
	/* This event is forwarded by the cursor when a pointer emits a _relative_
	 * pointer motion event (i.e. a delta) */
	struct perennis_server *server =
		wl_container_of(listener, server, cursor_motion);
	struct wlr_pointer_motion_event *event = data;
	/* The cursor doesn't move unless we tell it to. The cursor automatically
	 * handles constraining the motion to the output layout, as well as any
	 * special configuration applied for the specific input device which
	 * generated the event. You can pass NULL for the device if you want to move
	 * the cursor around without any input. */
	wlr_cursor_move(server->cursor, &event->pointer->base,
			event->delta_x, event->delta_y);
	process_cursor_motion(server, event->time_msec);
}

static void server_cursor_motion_absolute(
		struct wl_listener *listener, void *data) {
	/* This event is forwarded by the cursor when a pointer emits an _absolute_
	 * motion event, from 0..1 on each axis. This happens, for example, when
	 * wlroots is running under a Wayland window rather than KMS+DRM, and you
	 * move the mouse over the window. You could enter the window from any edge,
	 * so we have to warp the mouse there. There is also some hardware which
	 * emits these events. */
	struct perennis_server *server =
		wl_container_of(listener, server, cursor_motion_absolute);
	struct wlr_pointer_motion_absolute_event *event = data;
	wlr_cursor_warp_absolute(server->cursor, &event->pointer->base, event->x,
		event->y);
	process_cursor_motion(server, event->time_msec);
}

/* Handle a press that landed on a decorated window's titlebar or edge. Returns
 * true if the event was ours to take — the client must not see it at all. */
static bool window_handle_press(struct perennis_server *server, uint32_t button) {
	if (button != BTN_LEFT) {
		return false;
	}
	double lx = server->cursor->x, ly = server->cursor->y;
	struct perennis_toplevel *toplevel = toplevel_at_window(server, lx, ly);
	if (toplevel == NULL || toplevel->titlebar_height == 0) {
		/* Undecorated windows keep their client-side borders, and with them
		 * the client's own resize handles. */
		return false;
	}

	/* Edges are checked first so the top edge still resizes rather than
	 * starting a move — the titlebar sits right on top of it. */
	uint32_t edges = toplevel_resize_edges(toplevel, lx, ly);
	if (edges != WLR_EDGE_NONE) {
		begin_interactive(toplevel, PERENNIS_CURSOR_RESIZE, edges);
		focus_toplevel(toplevel);
		return true;
	}
	if (ly >= toplevel->scene_tree->node.y + TITLEBAR_H) {
		return false; /* the body of the window belongs to the client */
	}

	switch (titlebar_button_at(toplevel, lx)) {
	case 0:
		wlr_xdg_toplevel_send_close(toplevel->xdg_toplevel);
		break;
	case 1:
		toplevel_set_minimized(toplevel, true);
		/* Not to the focus_toplevel() below: focusing a minimized window is
		 * exactly how one is restored, so falling through would undo the
		 * click on the spot. */
		return true;
	case 2:
		toplevel_set_maximized(toplevel, !toplevel->maximized);
		break;
	default:
		/* The bar itself: drag the window around. */
		begin_interactive(toplevel, PERENNIS_CURSOR_MOVE, 0);
		break;
	}
	focus_toplevel(toplevel);
	return true;
}

static void server_cursor_button(struct wl_listener *listener, void *data) {
	/* This event is forwarded by the cursor when a pointer emits a button
	 * event. */
	struct perennis_server *server =
		wl_container_of(listener, server, cursor_button);
	struct wlr_pointer_button_event *event = data;

	/* Titlebar clicks are the compositor's business, so they are decided
	 * before anything reaches the client — and the release that follows is
	 * swallowed too, so the client never sees half of a click. */
	if (event->state == WL_POINTER_BUTTON_STATE_PRESSED) {
		if (window_handle_press(server, event->button)) {
			server->titlebar_grab = true;
			return;
		}
	} else if (server->titlebar_grab) {
		server->titlebar_grab = false;
		reset_cursor_mode(server);
		return;
	}

	/* Notify the client with pointer focus that a button press has occurred */
	wlr_seat_pointer_notify_button(server->seat,
			event->time_msec, event->button, event->state);
	if (event->state == WL_POINTER_BUTTON_STATE_RELEASED) {
		/* If you released any buttons, we exit interactive move/resize mode. */
		reset_cursor_mode(server);
	} else {
		/* Focus that client if the button was _pressed_ */
		double sx, sy;
		struct wlr_surface *surface = NULL;
		struct perennis_toplevel *toplevel = desktop_toplevel_at(server,
				server->cursor->x, server->cursor->y, &surface, &sx, &sy);
		if (toplevel != NULL) {
			focus_toplevel(toplevel);
		} else if (surface != NULL) {
			/* A layer surface (top bar, dock, launcher) may take keyboard
			 * focus on demand when clicked. */
			struct wlr_layer_surface_v1 *layer =
				wlr_layer_surface_v1_try_from_wlr_surface(surface);
			if (layer != NULL && layer->data != NULL &&
					layer->current.keyboard_interactive ==
					ZWLR_LAYER_SURFACE_V1_KEYBOARD_INTERACTIVITY_ON_DEMAND) {
				focus_layer_surface(layer->data);
			} else if (layer != NULL && layer->current.layer ==
					ZWLR_LAYER_SHELL_V1_LAYER_BACKGROUND) {
				/* 바탕화면을 눌렀다. 띠·독도 layer surface지만 그쪽을 눌렀다고
				 * 포커스를 놓으면 안 된다 (macOS도 메뉴바를 눌러도 앞 앱은
				 * 그대로다) — 그래서 배경 layer일 때만 놓는다. */
				unfocus_toplevel(server);
			}
		} else {
			/* 아무것도 안 그려진 자리 — 바탕화면과 같은 뜻이다. */
			unfocus_toplevel(server);
		}
	}
}

static void server_cursor_axis(struct wl_listener *listener, void *data) {
	/* This event is forwarded by the cursor when a pointer emits an axis event,
	 * for example when you move the scroll wheel. */
	struct perennis_server *server =
		wl_container_of(listener, server, cursor_axis);
	struct wlr_pointer_axis_event *event = data;
	/* Notify the client with pointer focus of the axis event. */
	wlr_seat_pointer_notify_axis(server->seat,
			event->time_msec, event->orientation, event->delta,
			event->delta_discrete, event->source, event->relative_direction);
}

static void server_cursor_frame(struct wl_listener *listener, void *data) {
	/* This event is forwarded by the cursor when a pointer emits an frame
	 * event. Frame events are sent after regular pointer events to group
	 * multiple events together. For instance, two axis events may happen at the
	 * same time, in which case a frame event won't be sent in between. */
	struct perennis_server *server =
		wl_container_of(listener, server, cursor_frame);
	/* Notify the client with pointer focus of the frame event. */
	wlr_seat_pointer_notify_frame(server->seat);
}

static void output_frame(struct wl_listener *listener, void *data) {
	/* This function is called every time an output is ready to display a frame,
	 * generally at the output's refresh rate (e.g. 60Hz). */
	struct perennis_output *output = wl_container_of(listener, output, frame);
	struct wlr_scene *scene = output->server->scene;

	struct wlr_scene_output *scene_output = wlr_scene_get_scene_output(
		scene, output->wlr_output);

	/* Render the scene if needed and commit the output */
	wlr_scene_output_commit(scene_output, NULL);

	struct timespec now;
	clock_gettime(CLOCK_MONOTONIC, &now);
	wlr_scene_output_send_frame_done(scene_output, &now);
}

static void output_request_state(struct wl_listener *listener, void *data) {
	/* This function is called when the backend requests a new state for
	 * the output. For example, Wayland and X11 backends request a new mode
	 * when the output window is resized. */
	struct perennis_output *output = wl_container_of(listener, output, request_state);
	const struct wlr_output_event_request_state *event = data;
	wlr_output_commit_state(output->wlr_output, event->state);
	/* 모드가 바뀌었으면 로딩 배경도 새 크기에 맞춘다. */
	loading_output_update(output);
}

static void output_destroy(struct wl_listener *listener, void *data) {
	struct perennis_output *output = wl_container_of(listener, output, destroy);

	/* 이 출력 몫의 로딩 노드는 우리가 만든 것이라 직접 치운다. */
	if (output->loading_bg != NULL) {
		wlr_scene_node_destroy(&output->loading_bg->node);
	}
	if (output->loading_star != NULL) {
		wlr_scene_node_destroy(&output->loading_star->node);
	}
	if (output->loading_bar_track != NULL) {
		wlr_scene_node_destroy(&output->loading_bar_track->node);
	}
	if (output->loading_bar_fill != NULL) {
		wlr_scene_node_destroy(&output->loading_bar_fill->node);
	}

	wl_list_remove(&output->frame.link);
	wl_list_remove(&output->request_state.link);
	wl_list_remove(&output->destroy.link);
	wl_list_remove(&output->link);
	free(output);
}

/* The mode named by PERENNIS_OUTPUT_MODE ("1920x1080"), or NULL to leave the
 * choice to the monitor. */
static struct wlr_output_mode *output_mode_from_env(struct wlr_output *output) {
	const char *wanted = getenv("PERENNIS_OUTPUT_MODE");
	int width, height;
	if (wanted == NULL || sscanf(wanted, "%dx%d", &width, &height) != 2) {
		return NULL;
	}
	struct wlr_output_mode *mode;
	wl_list_for_each(mode, &output->modes, link) {
		if (mode->width == width && mode->height == height) {
			return mode;
		}
	}
	wlr_log(WLR_ERROR, "PERENNIS_OUTPUT_MODE=%s: no such mode on %s",
		wanted, output->name);
	return NULL;
}

/* 부팅 로딩화면의 배경. 검정 하나만 쓰므로 알파는 1.0. */
static const float loading_bg_color[4] = {0.0f, 0.0f, 0.0f, 1.0f};

/* 배경화면이 뜨더라도 최소 이만큼은 보여준다. 셸은 컴포지터 시작 0.2초쯤
 * 뒤에 배경을 매핑하는데, 그대로 걷으면 ✦가 한 프레임도 안 남는다. */
#define LOADING_MIN_MS 2000
/* 배경화면이 끝내 안 뜨는 경우의 안전장치. 검은 화면에 갇히는 것보다 낫다. */
#define LOADING_SAFETY_MS 3000

/* ✦ 아래 진행 바. 레퍼런스(macOS Mojave 부팅화면, 1920x1080) 실측값이다:
 * 전체 폭 234px, 높이 6px, 화면 중앙에서 178px 아래, 가로는 가운데 정렬.
 * 왼쪽부터 채워지고 나머지는 어두운 트랙으로 남는다. 색은 나머지 코드와
 * 같은 방식으로 sRGB 값을 0~1로 옮겼다 (38/255, 213/255). 회색조다. */
#define LOADING_BAR_W 234
#define LOADING_BAR_H 6
#define LOADING_BAR_TOP 178
#define LOADING_BAR_TRACK 0.149f
#define LOADING_BAR_FILL 0.835f

/* 픽셀을 CPU 메모리째 감싼 버퍼. gbm 할당자로 만들면 이 VM(virtio-gpu)에서
 * begin_data_ptr_access가 실패해 픽셀을 넣을 수 없다. 렌더러는 이 버퍼를
 * 텍스처로 올릴 때 같은 통로(data ptr)로 읽어간다. */
struct loading_pixel_buffer {
	struct wlr_buffer base;
	unsigned char *data;
	size_t stride;
};

static void loading_pixel_buffer_destroy(struct wlr_buffer *buffer) {
	struct loading_pixel_buffer *buf = wl_container_of(buffer, buf, base);
	free(buf->data);
	free(buf);
}

static bool loading_pixel_buffer_begin_access(struct wlr_buffer *buffer,
		uint32_t flags, void **data, uint32_t *format, size_t *stride) {
	struct loading_pixel_buffer *buf = wl_container_of(buffer, buf, base);
	*data = buf->data;
	*format = DRM_FORMAT_ARGB8888;
	*stride = buf->stride;
	return true;
}

static void loading_pixel_buffer_end_access(struct wlr_buffer *buffer) {
	/* 픽셀을 밖에서 고치지 않으므로 끝낼 것이 없다. */
}

static const struct wlr_buffer_impl loading_pixel_buffer_impl = {
	.destroy = loading_pixel_buffer_destroy,
	.begin_data_ptr_access = loading_pixel_buffer_begin_access,
	.end_data_ptr_access = loading_pixel_buffer_end_access,
};

/* 픽셀 배열을 복사해 버퍼로 만든다. stride는 바이트 단위. 실패하면 NULL —
 * 호출부는 그 조각 없이 진행한다. */
static struct wlr_buffer *loading_pixel_buffer_create(int width, int height,
		const unsigned char *pixels, size_t stride) {
	struct loading_pixel_buffer *buffer = calloc(1, sizeof(*buffer));
	if (buffer == NULL) {
		return NULL;
	}
	buffer->data = malloc(stride * (size_t)height);
	if (buffer->data == NULL) {
		free(buffer);
		return NULL;
	}
	memcpy(buffer->data, pixels, stride * (size_t)height);
	buffer->stride = stride;
	wlr_buffer_init(&buffer->base, &loading_pixel_buffer_impl, width, height);
	/* 프로세스가 끝날 때까지 붙잡고 쓴다. 그래서 여기서 drop하지 않는다. */
	return &buffer->base;
}

/* ✦는 글리프라 미리 구운 loading-star.h를 그대로 쓴다 */
static struct wlr_buffer *loading_star_buffer_create(void) {
	struct wlr_buffer *buffer = loading_pixel_buffer_create(
		loading_star_WIDTH, loading_star_HEIGHT, loading_star_PIXELS,
		(size_t)loading_star_WIDTH * 4);
	if (buffer == NULL) {
		wlr_log(WLR_ERROR, "loading: 별 버퍼를 만들지 못했다");
	}
	return buffer;
}

/* 진행 바를 알약 모양으로 굽는다 — 양 끝이 반지름 3인 반원이고, 픽셀마다 4x4
 * 슈퍼샘플링으로 가장자리를 부드럽게 만든다. 레퍼런스가 그렇다: 트랙은 양 끝이
 * 둥글고, 채워진 부분은 왼쪽 끝만 둥글고 오른쪽은 각진 채로 자란다. 그래서
 * 이 알약을 잘라 쓰면 두 모양이 한 버퍼에서 나온다 (아래 anim_tick).
 *
 * 모양을 헤더로 굽지 않고 여기서 계산하는 이유: 알약은 순수한 도형이라
 * LOADING_BAR_W/H를 고치면 모양이 저절로 따라온다. 굽어 두면 상수와 그림이
 * 어긋나도 아무도 모른다. */
static struct wlr_buffer *loading_bar_buffer_create(float value) {
	const int w = LOADING_BAR_W, h = LOADING_BAR_H, r = h / 2;
	const unsigned char c = (unsigned char)(value * 255.0f + 0.5f);
	size_t stride = (size_t)w * 4;
	unsigned char *pixels = calloc((size_t)h, stride);
	if (pixels == NULL) {
		return NULL;
	}
	for (int y = 0; y < h; y++) {
		for (int x = 0; x < w; x++) {
			int hits = 0;
			for (int sy = 0; sy < 4; sy++) {
				for (int sx = 0; sx < 4; sx++) {
					double px = x + (sx + 0.5) / 4.0;
					double py = y + (sy + 0.5) / 4.0;
					/* 가장 가까운 반원 중심까지의 거리로 판정한다. */
					double cx = px < r ? r : (px > w - r ? w - r : px);
					double dx = px - cx, dy = py - r;
					if (dx * dx + dy * dy <= (double)r * r) {
						hits++;
					}
				}
			}
			unsigned char a = (unsigned char)(hits * 255 / 16);
			unsigned char *p = pixels + (size_t)y * stride + (size_t)x * 4;
			/* DRM_FORMAT_ARGB8888은 premultiplied — 색에 알파를 미리 곱한다. */
			p[0] = p[1] = p[2] = (unsigned char)(c * a / 255);
			p[3] = a;
		}
	}
	struct wlr_buffer *buffer =
		loading_pixel_buffer_create(w, h, pixels, stride);
	free(pixels);
	if (buffer == NULL) {
		wlr_log(WLR_ERROR, "loading: 진행 바 버퍼를 만들지 못했다");
	}
	return buffer;
}

/* 출력 하나의 로딩 배경·✦·진행 바를 출력 크기에 맞춘다. 출력 모드가 바뀌면
 * 다시 부른다. */
static void loading_output_update(struct perennis_output *output) {
	if (output->loading_bg == NULL) {
		return;
	}
	struct wlr_box box;
	wlr_output_layout_get_box(output->server->output_layout,
		output->wlr_output, &box);
	wlr_scene_rect_set_size(output->loading_bg, box.width, box.height);
	wlr_scene_node_set_position(&output->loading_bg->node, box.x, box.y);
	if (output->loading_star != NULL) {
		wlr_scene_node_set_position(&output->loading_star->node,
			box.x + (box.width - loading_star_WIDTH) / 2,
			box.y + (box.height - loading_star_HEIGHT) / 2);
	}
	/* 진행 바는 ✦가 아니라 화면 중앙을 기준으로 놓는다 — 그래야 ✦ 크기를
	 * 나중에 바꿔도 레퍼런스에서 잰 위치가 흔들리지 않는다. */
	int bar_x = box.x + (box.width - LOADING_BAR_W) / 2;
	int bar_y = box.y + box.height / 2 + LOADING_BAR_TOP;
	if (output->loading_bar_track != NULL) {
		wlr_scene_node_set_position(&output->loading_bar_track->node,
			bar_x, bar_y);
	}
	if (output->loading_bar_fill != NULL) {
		wlr_scene_node_set_position(&output->loading_bar_fill->node,
			bar_x, bar_y);
	}
}

/* 로딩화면이 뜬 뒤 흐른 시간. */
static long loading_elapsed_ms(struct perennis_server *server) {
	struct timespec now;
	clock_gettime(CLOCK_MONOTONIC, &now);
	return (now.tv_sec - server->loading_start.tv_sec) * 1000 +
		(now.tv_nsec - server->loading_start.tv_nsec) / 1000000;
}

/* 로딩화면을 걷는다. 최소 표시 시간이 지났거나, 안전 시간이 지났을 때. */
static void loading_screen_hide(struct perennis_server *server) {
	if (!server->loading_visible) {
		return;
	}
	server->loading_visible = false;
	if (server->loading_tree != NULL) {
		wlr_scene_node_set_enabled(&server->loading_tree->node, false);
	}
	wlr_log(WLR_INFO, "loading: %ldms 만에 걷었다", loading_elapsed_ms(server));
	if (server->loading_timeout != NULL) {
		/* 0은 타이머를 끄라는 뜻이다. 소스는 종료 때 한 번만 없앤다 —
		 * 콜백 안에서 wl_event_source_remove를 부르면 위험하다. */
		wl_event_source_timer_update(server->loading_timeout, 0);
	}
	if (server->loading_anim != NULL) {
		wl_event_source_timer_update(server->loading_anim, 0);
	}
}

/* 진행 바를 채운다. 부팅 진행률을 알 방법이 없어서 최소 표시 시간에 맞춰
 * 0에서 100%까지 간다 — macOS의 이 바도 실제 진행률이 아니라 "하고 있다"는
 * 표시다. 창 애니메이션과 마찬가지로 프레임 수가 아니라 시간의 함수다. */
static int loading_anim_tick(void *data) {
	struct perennis_server *server = data;
	double t = (double)loading_elapsed_ms(server) / LOADING_MIN_MS;
	if (t > 1.0) {
		t = 1.0;
	}
	/* 알약을 왼쪽부터 잘라 쓴다 — 왼쪽 끝은 둥글고 오른쪽 끝은 각진 채로
	 * 자라다가, 다 차면 알약 전체가 드러나 양 끝이 둥글게 보인다. */
	struct wlr_fbox src = {0, 0, LOADING_BAR_W * t, LOADING_BAR_H};
	int width = (int)src.width;
	struct perennis_output *output;
	wl_list_for_each(output, &server->outputs, link) {
		struct wlr_scene_buffer *fill = output->loading_bar_fill;
		if (fill == NULL) {
			continue;
		}
		/* 목적지 크기도 같이 준다. source_box만 주면 잘린 영역이 원래
		 * 버퍼 폭(234)까지 늘어나서 왼쪽 반원이 옆으로 퍼진다. */
		wlr_scene_buffer_set_source_box(fill, &src);
		wlr_scene_buffer_set_dest_size(fill, width, LOADING_BAR_H);
	}
	wl_event_source_timer_update(server->loading_anim,
		t < 1.0 ? ANIM_TICK_MS : 0);
	return 0;
}

/* 셸의 배경화면이 떴다. 그래도 최소 표시 시간은 채우고 걷는다 — 두 경우가
 * 같은 타이머를 쓰므로, 다 되기 전이면 남은 시간으로 다시 건다. */
static void loading_background_mapped(struct perennis_server *server) {
	if (!server->loading_visible) {
		return;
	}
	long elapsed = loading_elapsed_ms(server);
	if (elapsed >= LOADING_MIN_MS) {
		loading_screen_hide(server);
		return;
	}
	server->loading_bg_mapped = true;
	wl_event_source_timer_update(server->loading_timeout,
		LOADING_MIN_MS - elapsed);
}

static int loading_timeout_fire(void *data) {
	struct perennis_server *server = data;
	if (!server->loading_bg_mapped) {
		wlr_log(WLR_INFO, "loading: 배경화면이 안 떠서 안전 시간에 걷는다");
	}
	loading_screen_hide(server);
	return 0;
}

static void server_new_output(struct wl_listener *listener, void *data) {
	/* This event is raised by the backend when a new output (aka a display or
	 * monitor) becomes available. */
	struct perennis_server *server =
		wl_container_of(listener, server, new_output);
	struct wlr_output *wlr_output = data;

	/* Configures the output created by the backend to use our allocator
	 * and our renderer. Must be done once, before committing the output */
	wlr_output_init_render(wlr_output, server->allocator, server->renderer);

	/* The output may be disabled, switch it on. */
	struct wlr_output_state state;
	wlr_output_state_init(&state);
	wlr_output_state_set_enabled(&state, true);

	/* Some backends don't have modes. DRM+KMS does, and we need to set a mode
	 * before we can use the output. The mode is a tuple of (width, height,
	 * refresh rate), and each monitor supports only a specific set of modes. We
	 * pick the monitor's preferred mode unless PERENNIS_OUTPUT_MODE names another
	 * one — the VM's virtual GPU calls a smaller mode preferred than the screen
	 * really is, and there is no config file to say otherwise yet. */
	struct wlr_output_mode *mode = output_mode_from_env(wlr_output);
	if (mode == NULL) {
		mode = wlr_output_preferred_mode(wlr_output);
	}
	if (mode != NULL) {
		wlr_output_state_set_mode(&state, mode);
	}

	/* Atomically applies the new output state. */
	wlr_output_commit_state(wlr_output, &state);
	wlr_output_state_finish(&state);

	/* Allocates and configures our state for this output */
	struct perennis_output *output = calloc(1, sizeof(*output));
	output->wlr_output = wlr_output;
	output->server = server;

	/* Sets up a listener for the frame event. */
	output->frame.notify = output_frame;
	wl_signal_add(&wlr_output->events.frame, &output->frame);

	/* Sets up a listener for the state request event. */
	output->request_state.notify = output_request_state;
	wl_signal_add(&wlr_output->events.request_state, &output->request_state);

	/* Sets up a listener for the destroy event. */
	output->destroy.notify = output_destroy;
	wl_signal_add(&wlr_output->events.destroy, &output->destroy);

	wl_list_insert(&server->outputs, &output->link);

	/* Adds this to the output layout. The add_auto function arranges outputs
	 * from left-to-right in the order they appear. A more sophisticated
	 * compositor would let the user configure the arrangement of outputs in the
	 * layout.
	 *
	 * The output layout utility automatically adds a wl_output global to the
	 * display, which Wayland clients can see to find out information about the
	 * output (such as DPI, scale factor, manufacturer, etc).
	 */
	struct wlr_output_layout_output *l_output = wlr_output_layout_add_auto(server->output_layout,
		wlr_output);
	struct wlr_scene_output *scene_output = wlr_scene_output_create(server->scene, wlr_output);
	wlr_scene_output_layout_add_output(server->scene_layout, l_output, scene_output);

	/* 로딩화면: 출력마다 검정 배경과 가운데 ✦. 셸의 배경화면이 매핑되면
	 * loading_tree가 통째로 꺼지므로, 여기서는 만들기만 한다. */
	output->loading_bg = wlr_scene_rect_create(server->loading_tree, 0, 0,
		loading_bg_color);
	if (server->loading_star_buffer != NULL) {
		output->loading_star = wlr_scene_buffer_create(server->loading_tree,
			server->loading_star_buffer);
	}
	if (server->loading_bar_track_buffer != NULL) {
		output->loading_bar_track = wlr_scene_buffer_create(
			server->loading_tree, server->loading_bar_track_buffer);
	}
	if (server->loading_bar_fill_buffer != NULL) {
		output->loading_bar_fill = wlr_scene_buffer_create(
			server->loading_tree, server->loading_bar_fill_buffer);
		/* 폭 0에서 시작한다. 이게 없으면 첫 anim_tick 전까지 — 컴포지터가
		 * 뜨자마자의 몇 프레임 — 알약 전체가 채워진 채로 보인다. */
		struct wlr_fbox empty = {0, 0, 0, LOADING_BAR_H};
		wlr_scene_buffer_set_source_box(output->loading_bar_fill, &empty);
	}
	loading_output_update(output);
}

static void xdg_toplevel_map(struct wl_listener *listener, void *data) {
	/* Called when the surface is mapped, or ready to display on-screen. */
	struct perennis_toplevel *toplevel = wl_container_of(listener, toplevel, map);

	wl_list_insert(&toplevel->server->toplevels, &toplevel->link);
	toplevel->mapped = true;

	/* Diagnostic: pairs with "session: logout requested (windows=N)" so a
	 * logout that reports zero windows can be told apart from a misread log. */
	wlr_log(WLR_INFO, "toplevel mapped (%d windows)",
		wl_list_length(&toplevel->server->toplevels));

	/* Park it below where it belongs and let the slide bring it up. Doing this
	 * before anim_start() matters: the animation takes its start from wherever
	 * the node is at that moment. */
	struct wlr_scene_node *node = &toplevel->scene_tree->node;
	int rest_x = node->x, rest_y = node->y;
	wlr_scene_node_set_position(node, rest_x, rest_y + ANIM_SLIDE_PX);
	anim_start(toplevel, rest_x, rest_y, false);

	focus_toplevel(toplevel);
}

static void xdg_toplevel_unmap(struct wl_listener *listener, void *data) {
	/* Called when the surface is unmapped, and should no longer be shown. */
	struct perennis_toplevel *toplevel = wl_container_of(listener, toplevel, unmap);

	/* Reset the cursor mode if the grabbed toplevel was unmapped. */
	if (toplevel == toplevel->server->grabbed_toplevel) {
		reset_cursor_mode(toplevel->server);
	}

	/* X 버튼으로 창을 닫으면 unmap이 먼저 온다. 이 창의 메뉴를 셸이 아직
	 * 들고 있다면 놓아야 한다 — 안 그러면 방금 닫힌 창의 메뉴가 메뉴바에
	 * 그대로 남는다 (사용자 실측: 파이어폭스).
	 *
	 * 두 경우를 다 본다: 포커스가 아직 이 창에 있을 때(아래 첫 줄), 그리고
	 * 이미 비어 있을 때(둘째 줄)다. 표면이 사라지면 wlroots가 키보드 포커스를
	 * 먼저 비울 수 있고, 그때는 focused_toplevel()이 NULL이라 첫 줄만으로는
	 * 놓친다. 포커스가 **다른 창**에 있으면 부르지 않는다 — 그 창까지 놓아
	 * 버린다. 비어 있을 때 부르는 것은 안전하다: prev_surface가 NULL이라
	 * 셸에 "앞에 아무것도 없다"를 다시 알릴 뿐이다.
	 *
	 * unfocus_toplevel()이 먼저다: 그 안의 toplevel_from_xdg()가 이 목록을
	 * 뒤져서 이 창의 foreign 핸들을 찾는다. */
	struct wlr_seat *seat = toplevel->server->seat;
	if (seat->keyboard_state.focused_surface == NULL ||
			focused_toplevel(toplevel->server) == toplevel) {
		unfocus_toplevel(toplevel->server);
	}
	wl_list_remove(&toplevel->link);
	toplevel->mapped = false;
	/* 이 창이 목록에서 빠지는 유일한 자리라, 로그아웃이 끝났는지도 여기서 본다. */
	session_logout_check(toplevel->server);
}

/* The scene buffer node holding `surface`'s pixels, anywhere under `tree`.
 * A plain child scan is not enough: wlr_scene_surface_create() nests the node in
 * a subsurface tree. */
static struct wlr_scene_buffer *find_surface_buffer(struct wlr_scene_tree *tree,
		struct wlr_surface *surface) {
	struct wlr_scene_node *node;
	wl_list_for_each(node, &tree->children, link) {
		if (node->type == WLR_SCENE_NODE_BUFFER) {
			struct wlr_scene_buffer *buffer = wlr_scene_buffer_from_node(node);
			struct wlr_scene_surface *scene_surface =
				wlr_scene_surface_try_from_buffer(buffer);
			if (scene_surface != NULL && scene_surface->surface == surface) {
				return buffer;
			}
		} else if (node->type == WLR_SCENE_NODE_TREE) {
			struct wlr_scene_buffer *found = find_surface_buffer(
				wlr_scene_tree_from_node(node), surface);
			if (found != NULL) {
				return found;
			}
		}
	}
	return NULL;
}

/* 진단용 (임시 — 원인이 확정되면 지운다).
 *
 * 창의 씬 트리를 한 줄씩 찍는다. 로그로 표면 버퍼에 반경이 걸린 것을 확인했는데도
 * 화면이 각지다면, 반경 없는 다른 노드가 그 위를 덮고 있다는 뜻이다 — 파이어폭스는
 * 서브서피스를 쓰고 그 버퍼에는 반경이 없다. find_surface_buffer()는 루트 표면 버퍼
 * 하나만 찾으므로 그 경우를 로그로는 볼 수 없다. 그래서 노드마다 종류·절대 좌표·
 * 크기·반경·어느 표면인지를 본다.
 *
 * 노드 수나 최대화 상태가 바뀔 때만 찍는다. 매 커밋마다 찍으면 로그가 수 MB가 되고,
 * 리사이즈 중에는 dst 크기가 프레임마다 바뀌어 더 심하다. */
static int count_scene_nodes(struct wlr_scene_node *node) {
	int count = 1;
	if (node->type == WLR_SCENE_NODE_TREE) {
		struct wlr_scene_node *child;
		wl_list_for_each(child, &wlr_scene_tree_from_node(node)->children, link) {
			count += count_scene_nodes(child);
		}
	}
	return count;
}

/* 위에서 아래로 찍는다 — 부모 줄 다음에 자식 줄이 온다. 순서가 뒤집히면
 * 어느 노드가 어느 노드 위에 그려지는지 읽을 수 없다. */
static void dump_scene_node(struct wlr_scene_node *node, int depth,
		struct wlr_surface *root_surface) {
	int lx, ly;
	wlr_scene_node_coords(node, &lx, &ly);

	char detail[220] = "";
	const char *kind;
	switch (node->type) {
	case WLR_SCENE_NODE_TREE:
		kind = "tree";
		break;
	case WLR_SCENE_NODE_RECT:;
		struct wlr_scene_rect *rect = wlr_scene_rect_from_node(node);
		kind = "rect";
		snprintf(detail, sizeof(detail),
			" size=%dx%d r=%d,%d,%d,%d color=%.2f,%.2f,%.2f",
			rect->width, rect->height,
			rect->corners.top_left, rect->corners.top_right,
			rect->corners.bottom_right, rect->corners.bottom_left,
			rect->color[0], rect->color[1], rect->color[2]);
		break;
	case WLR_SCENE_NODE_BUFFER:;
		struct wlr_scene_buffer *buffer = wlr_scene_buffer_from_node(node);
		struct wlr_scene_surface *ss = wlr_scene_surface_try_from_buffer(buffer);
		kind = "buffer";
		snprintf(detail, sizeof(detail),
			" dst=%dx%d srcbuf=%dx%d r=%d,%d,%d,%d surf=%s clip=%d,%d %dx%d",
			buffer->dst_width, buffer->dst_height,
			buffer->buffer != NULL ? buffer->buffer->width : -1,
			buffer->buffer != NULL ? buffer->buffer->height : -1,
			buffer->corners.top_left, buffer->corners.top_right,
			buffer->corners.bottom_right, buffer->corners.bottom_left,
			ss == NULL ? "none" :
				(ss->surface == root_surface ? "ROOT" : "SUB"),
			ss != NULL ? ss->WLR_PRIVATE.clip.x : -1,
			ss != NULL ? ss->WLR_PRIVATE.clip.y : -1,
			ss != NULL ? ss->WLR_PRIVATE.clip.width : -1,
			ss != NULL ? ss->WLR_PRIVATE.clip.height : -1);
		break;
	default:
		kind = "other";
		break;
	}

	wlr_log(WLR_INFO, "DUMP %*s%s at=%d,%d on=%d%s", depth * 2, "", kind,
		lx, ly, node->enabled, detail);

	if (node->type == WLR_SCENE_NODE_TREE) {
		struct wlr_scene_node *child;
		wl_list_for_each(child, &wlr_scene_tree_from_node(node)->children, link) {
			dump_scene_node(child, depth + 1, root_surface);
		}
	}
}

static void dump_toplevel_scene(struct perennis_toplevel *toplevel) {
	int count = count_scene_nodes(&toplevel->scene_tree->node);
	if (count == toplevel->debug_node_count &&
			toplevel->maximized == toplevel->debug_maximized) {
		return;
	}
	toplevel->debug_node_count = count;
	toplevel->debug_maximized = toplevel->maximized;

	struct wlr_surface *root = toplevel->xdg_toplevel->base->surface;
	struct wlr_box *geo = &toplevel->xdg_toplevel->base->geometry;
	wlr_log(WLR_INFO, "DUMP ---- %s geo=%d,%d %dx%d max=%d bar=%d ----",
		toplevel->xdg_toplevel->app_id != NULL ?
			toplevel->xdg_toplevel->app_id : "(none)",
		geo->x, geo->y, geo->width, geo->height,
		toplevel->maximized, toplevel->titlebar_height);
	dump_scene_node(&toplevel->scene_tree->node, 0, root);
	wlr_log(WLR_INFO, "DUMP ---- end (%d nodes) ----", count);
}

/* Whichever of the two is the window's top edge carries the top curve: our
 * titlebar when we draw one, the client surface when the client draws its own
 * decorations (Firefox). Both get the bottom curve. Maximized windows keep all
 * four square — they touch the screen edges. */
static void toplevel_apply_corners(struct perennis_toplevel *toplevel) {
	int radius = toplevel->maximized ? 0 : WINDOW_RADIUS;
	/* No titlebar means the client surface *is* the top edge. */
	int top = toplevel->titlebar_height == 0 ? radius : 0;

	/* The client may draw its own shadow in the margin between the buffer and
	 * its window geometry (Firefox does, 25px on each side). Rounded corners on
	 * the buffer land inside that margin, so the visible window stays square.
	 * Clipping the surface to the geometry makes the rounded corners land on
	 * the window itself. Geometry equals the surface for clients without a
	 * shadow margin, so this is a no-op for them. */
	struct wlr_box clip = toplevel->xdg_toplevel->base->geometry;
	wlr_scene_subsurface_tree_set_clip(&toplevel->surface_tree->node,
		wlr_box_empty(&clip) ? NULL : &clip);

	if (toplevel->surface_buffer == NULL) {
		toplevel->surface_buffer = find_surface_buffer(toplevel->surface_tree,
			toplevel->xdg_toplevel->base->surface);
	}
	/* No buffer yet (before the client's first commit), or nothing changed.
	 * The check matters: this runs on every commit, and re-setting the radius
	 * would damage the whole window every frame. */
	bool radius_changed = toplevel->surface_buffer != NULL &&
		(toplevel->corner_top != top || toplevel->corner_radius != radius);
	if (radius_changed) {
		wlr_scene_buffer_set_corner_radii(toplevel->surface_buffer,
			(struct fx_corner_radii){
				.top_left = top, .top_right = top,
				.bottom_left = radius, .bottom_right = radius});
		wlr_scene_rect_set_corner_radii(toplevel->titlebar_bar,
			(struct fx_corner_radii){.top_left = radius, .top_right = radius});
		toplevel->corner_top = top;
		toplevel->corner_radius = radius;
	}
	/* 진단용 (임시). 조기 반환 경로에서도 타야 한다 — 안 그러면 씬이 바뀐
	 * 순간을 놓친다. 중복 출력은 dump 쪽에서 자체적으로 막는다. */
	dump_toplevel_scene(toplevel);
}

static void xdg_toplevel_commit(struct wl_listener *listener, void *data) {
	/* Called when a new surface state is committed. */
	struct perennis_toplevel *toplevel = wl_container_of(listener, toplevel, commit);

	if (toplevel->xdg_toplevel->base->initial_commit) {
		/* When an xdg_surface performs an initial commit, the compositor must
		 * reply with a configure so the client can map the surface. perennis
		 * configures the xdg_toplevel with 0,0 size to let the client pick the
		 * dimensions itself. */
		wlr_xdg_toplevel_set_size(toplevel->xdg_toplevel, 0, 0);
	}

	/* Keep the bar as wide as the window. The client is free to resize itself
	 * whenever it likes, so this cannot be done once at creation. */
	wlr_scene_rect_set_size(toplevel->titlebar_bar,
		toplevel->xdg_toplevel->base->geometry.width, TITLEBAR_H);

	/* A decoration asked for before this window's first commit could not be
	 * answered yet; now it can. */
	struct perennis_decoration *decoration =
		decoration_for(toplevel->server, toplevel->xdg_toplevel);
	if (decoration != NULL) {
		decoration_apply_mode(decoration);
	}

	toplevel_apply_corners(toplevel);
}

static void xdg_toplevel_destroy(struct wl_listener *listener, void *data) {
	/* Called when the xdg_toplevel is destroyed. */
	struct perennis_toplevel *toplevel = wl_container_of(listener, toplevel, destroy);

	/* An in-flight slide holds a pointer to this toplevel. */
	anim_cancel(toplevel);

	wl_list_remove(&toplevel->map.link);
	wl_list_remove(&toplevel->unmap.link);
	wl_list_remove(&toplevel->commit.link);
	wl_list_remove(&toplevel->destroy.link);
	wl_list_remove(&toplevel->request_move.link);
	wl_list_remove(&toplevel->request_resize.link);
	wl_list_remove(&toplevel->request_maximize.link);
	wl_list_remove(&toplevel->request_minimize.link);
	wl_list_remove(&toplevel->request_fullscreen.link);
	wl_list_remove(&toplevel->set_title.link);
	wl_list_remove(&toplevel->set_app_id.link);
	/* Before the handle goes: it asserts that nobody is still listening to its
	 * request events, and our listener nodes would dangle in the freed struct
	 * anyway. Destroying it is also what tells the shell the window closed. */
	wl_list_remove(&toplevel->foreign_activate.link);
	wl_list_remove(&toplevel->foreign_close.link);
	/* The handle asserts that every request_* listener list is empty when it is
	 * destroyed, so these two have to go with the others or every exit aborts. */
	wl_list_remove(&toplevel->foreign_minimize.link);
	wl_list_remove(&toplevel->foreign_maximize.link);
	wlr_foreign_toplevel_handle_v1_destroy(toplevel->handle);

	/* The window tree is ours (wlroots only owns the surface tree inside it),
	 * so nobody else will clean it up. */
	wlr_scene_node_destroy(&toplevel->scene_tree->node);

	free(toplevel);
}

static void begin_interactive(struct perennis_toplevel *toplevel,
		enum perennis_cursor_mode mode, uint32_t edges) {
	/* This function sets up an interactive move or resize operation, where the
	 * compositor stops propagating pointer events to clients and instead
	 * consumes them itself, to move or resize windows. */
	struct perennis_server *server = toplevel->server;

	/* A slide in flight would fight the pointer for the window's position. */
	anim_cancel(toplevel);

	server->grabbed_toplevel = toplevel;
	server->cursor_mode = mode;

	if (mode == PERENNIS_CURSOR_MOVE) {
		server->grab_x = server->cursor->x - toplevel->scene_tree->node.x;
		server->grab_y = server->cursor->y - toplevel->scene_tree->node.y;
	} else {
		struct wlr_box *geo_box = &toplevel->xdg_toplevel->base->geometry;

		/* The client's geometry is the surface, which sits below the
		 * titlebar inside the window — the box we resize is the window. */
		double border_x = (toplevel->scene_tree->node.x + geo_box->x) +
			((edges & WLR_EDGE_RIGHT) ? geo_box->width : 0);
		double border_y = (toplevel->scene_tree->node.y + geo_box->y +
			toplevel->titlebar_height) +
			((edges & WLR_EDGE_BOTTOM) ? geo_box->height : 0);
		server->grab_x = server->cursor->x - border_x;
		server->grab_y = server->cursor->y - border_y;

		server->grab_geobox = *geo_box;
		server->grab_geobox.x += toplevel->scene_tree->node.x;
		server->grab_geobox.y += toplevel->scene_tree->node.y +
			toplevel->titlebar_height;

		server->resize_edges = edges;
	}
}

static void xdg_toplevel_request_move(
		struct wl_listener *listener, void *data) {
	/* This event is raised when a client would like to begin an interactive
	 * move, typically because the user clicked on their client-side
	 * decorations. Note that a more sophisticated compositor should check the
	 * provided serial against a list of button press serials sent to this
	 * client, to prevent the client from requesting this whenever they want. */
	struct perennis_toplevel *toplevel = wl_container_of(listener, toplevel, request_move);
	begin_interactive(toplevel, PERENNIS_CURSOR_MOVE, 0);
}

static void xdg_toplevel_request_resize(
		struct wl_listener *listener, void *data) {
	/* This event is raised when a client would like to begin an interactive
	 * resize, typically because the user clicked on their client-side
	 * decorations. Note that a more sophisticated compositor should check the
	 * provided serial against a list of button press serials sent to this
	 * client, to prevent the client from requesting this whenever they want. */
	struct wlr_xdg_toplevel_resize_event *event = data;
	struct perennis_toplevel *toplevel = wl_container_of(listener, toplevel, request_resize);
	begin_interactive(toplevel, PERENNIS_CURSOR_RESIZE, event->edges);
}

static void xdg_toplevel_request_maximize(
		struct wl_listener *listener, void *data) {
	/* This event is raised when a client would like to maximize itself,
	 * typically because the user clicked on the maximize button on client-side
	 * decorations. If the request was sent before an initial commit, we don't do
	 * anything and let the client finish the initial surface setup. */
	struct perennis_toplevel *toplevel =
		wl_container_of(listener, toplevel, request_maximize);
	struct wlr_xdg_toplevel *xdg_toplevel = toplevel->xdg_toplevel;
	if (!xdg_toplevel->base->initialized) {
		return;
	}
	if (toplevel->maximized == xdg_toplevel->requested.maximized) {
		/* The protocol requires an answer to every state request, even a
		 * no-op one, so send an empty configure. */
		wlr_xdg_surface_schedule_configure(xdg_toplevel->base);
		return;
	}
	toplevel_set_maximized(toplevel, xdg_toplevel->requested.maximized);
}

static void xdg_toplevel_request_minimize(
		struct wl_listener *listener, void *data) {
	/* Raised when a client asks to be minimized. Unlike maximize there is no
	 * requested state to read back — xdg-shell makes minimization one-way. */
	struct perennis_toplevel *toplevel =
		wl_container_of(listener, toplevel, request_minimize);
	if (!toplevel->xdg_toplevel->base->initialized) {
		return;
	}
	toplevel_set_minimized(toplevel, true);
}

static void xdg_toplevel_request_fullscreen(
		struct wl_listener *listener, void *data) {
	/* Just as with request_maximize, we must send a configure here. */
	struct perennis_toplevel *toplevel =
		wl_container_of(listener, toplevel, request_fullscreen);
	if (toplevel->xdg_toplevel->base->initialized) {
		wlr_xdg_surface_schedule_configure(toplevel->xdg_toplevel->base);
	}
}

/* What is left of the output once the exclusive zones of mapped layer surfaces
 * (the top bar, ...) are reserved. New toplevels start here so the bar does not
 * cover them. */
static struct wlr_box output_usable_area(struct perennis_server *server,
		struct wlr_output *output) {
	struct wlr_box box = {0};
	wlr_output_effective_resolution(output, &box.width, &box.height);

	struct perennis_layer_surface *layer_surface;
	wl_list_for_each(layer_surface, &server->layer_surfaces, link) {
		struct wlr_layer_surface_v1 *ls = layer_surface->layer_surface;
		if (ls->output != output || !ls->surface->mapped ||
				ls->current.exclusive_zone <= 0) {
			continue;
		}
		int zone = ls->current.exclusive_zone;
		/* One edge only, chosen by wlroots: a bar anchored to
		 * top|left|right reserves its height and nothing on the sides.
		 * Subtracting every anchored edge (what this used to do) left a
		 * maximized window narrower than the screen. */
		switch (wlr_layer_surface_v1_get_exclusive_edge(ls)) {
		case WLR_EDGE_TOP:
			box.y += zone;
			box.height -= zone;
			break;
		case WLR_EDGE_BOTTOM:
			box.height -= zone;
			break;
		case WLR_EDGE_LEFT:
			box.x += zone;
			box.width -= zone;
			break;
		case WLR_EDGE_RIGHT:
			box.width -= zone;
			break;
		case WLR_EDGE_NONE:
			break;
		}
	}
	return box;
}

/* The output a window currently sits on, falling back to the first one. */
static struct wlr_output *toplevel_output(struct perennis_server *server,
		struct perennis_toplevel *toplevel) {
	int x, y;
	wlr_scene_node_coords(&toplevel->scene_tree->node, &x, &y);
	struct wlr_output *output =
		wlr_output_layout_output_at(server->output_layout, x, y);
	if (output != NULL) {
		return output;
	}
	if (wl_list_empty(&server->outputs)) {
		return NULL;
	}
	struct perennis_output *fallback =
		wl_container_of(server->outputs.next, fallback, link);
	return fallback->wlr_output;
}

/* The output the pointer is on — where a new window should appear, so it opens
 * in front of the user rather than on whichever output was plugged in first. */
static struct wlr_output *cursor_output(struct perennis_server *server) {
	struct wlr_output *output = wlr_output_layout_output_at(
		server->output_layout, server->cursor->x, server->cursor->y);
	if (output != NULL) {
		return output;
	}
	if (wl_list_empty(&server->outputs)) {
		return NULL;
	}
	struct perennis_output *fallback =
		wl_container_of(server->outputs.next, fallback, link);
	return fallback->wlr_output;
}

/* Maximize or restore a window inside its output's usable area. wlroots does no
 * window management of its own, so we keep the previous geometry here. */
static void toplevel_set_maximized(struct perennis_toplevel *toplevel,
		bool maximized) {
	if (toplevel->maximized == maximized) {
		return;
	}
	struct perennis_server *server = toplevel->server;
	struct wlr_xdg_toplevel *xdg_toplevel = toplevel->xdg_toplevel;
	struct wlr_scene_node *node = &toplevel->scene_tree->node;

	if (maximized) {
		toplevel->saved.x = node->x;
		toplevel->saved.y = node->y;
		toplevel->saved.width = xdg_toplevel->base->geometry.width;
		toplevel->saved.height = xdg_toplevel->base->geometry.height;

		struct wlr_output *output = toplevel_output(server, toplevel);
		if (output != NULL) {
			/* Fills the output's usable area exactly. The layer-shell
			 * exclusive zones already keep it clear of the menu bar and
			 * the dock, so no extra gap is needed — and macOS maximized
			 * windows sit flush against the menu bar with nothing left
			 * over at the bottom. */
			struct wlr_box usable = output_usable_area(server, output);
			/* The client gets its new size immediately — only the position
			 * slides, since the size jumps with the client's next buffer
			 * anyway. */
			anim_start(toplevel, usable.x, usable.y, false);
			/* The titlebar is part of the window, so the client only
			 * gets what is left below it. */
			wlr_xdg_toplevel_set_size(xdg_toplevel, usable.width,
				usable.height - toplevel->titlebar_height);
		}
	} else {
		anim_start(toplevel, toplevel->saved.x, toplevel->saved.y, false);
		wlr_xdg_toplevel_set_size(xdg_toplevel,
			toplevel->saved.width, toplevel->saved.height);
	}

	toplevel->maximized = maximized;
	/* Square the corners when maximized, round them again when restored. */
	toplevel_apply_corners(toplevel);
	/* Tells the client, and schedules the configure the protocol requires. */
	wlr_xdg_toplevel_set_maximized(xdg_toplevel, maximized);
	if (toplevel->handle != NULL) {
		wlr_foreign_toplevel_handle_v1_set_maximized(toplevel->handle, maximized);
	}
}

/* See the ANIM_* definitions near the top of the file. */
struct perennis_anim {
	struct wl_list link;
	struct perennis_toplevel *toplevel;
	struct timespec start;
	int from_x, from_y;
	int to_x, to_y;
	/* Set on the minimize slide: it hides the window when it arrives, which is
	 * what makes the window disappear into the dock rather than blink out. */
	bool hide_at_end;
};

static double anim_now_ms(struct timespec *start) {
	struct timespec now;
	clock_gettime(CLOCK_MONOTONIC, &now);
	return (now.tv_sec - start->tv_sec) * 1000.0 +
		(now.tv_nsec - start->tv_nsec) / 1000000.0;
}

static void anim_remove(struct perennis_anim *anim) {
	wl_list_remove(&anim->link);
	if (anim->toplevel != NULL) {
		anim->toplevel->anim = NULL;
	}
	free(anim);
}

/* Cancel whatever slide this window has in flight. */
static void anim_cancel(struct perennis_toplevel *toplevel) {
	if (toplevel->anim != NULL) {
		anim_remove(toplevel->anim);
	}
}

/* Slide `toplevel` from where it is now to (to_x, to_y). Replaces any animation
 * already running for it. */
static void anim_start(struct perennis_toplevel *toplevel, int to_x, int to_y,
		bool hide_at_end) {
	anim_cancel(toplevel);

	struct perennis_anim *anim = calloc(1, sizeof(*anim));
	if (anim == NULL) {
		/* No animation is better than a window stuck at the wrong position. */
		wlr_scene_node_set_position(&toplevel->scene_tree->node, to_x, to_y);
		if (hide_at_end) {
			wlr_scene_node_set_enabled(&toplevel->scene_tree->node, false);
		}
		return;
	}
	anim->toplevel = toplevel;
	anim->from_x = toplevel->scene_tree->node.x;
	anim->from_y = toplevel->scene_tree->node.y;
	anim->to_x = to_x;
	anim->to_y = to_y;
	anim->hide_at_end = hide_at_end;
	clock_gettime(CLOCK_MONOTONIC, &anim->start);
	wl_list_insert(&toplevel->server->anims, &anim->link);
	toplevel->anim = anim;
	wl_event_source_timer_update(toplevel->server->anim_timer, ANIM_TICK_MS);
}

/* Advance every animation. Stops the timer once nothing is left to move, so an
 * idle desktop has no timer running at all. */
static int anim_tick(void *data) {
	struct perennis_server *server = data;
	struct perennis_anim *anim, *tmp;
	int remaining = 0;

	wl_list_for_each_safe(anim, tmp, &server->anims, link) {
		struct perennis_toplevel *toplevel = anim->toplevel;
		double t = anim_now_ms(&anim->start) / ANIM_MS;
		int x, y;

		if (t >= 1.0) {
			/* A window that slid away is put back where it started before it is
			 * hidden, so a minimized window's scene node is always at its resting
			 * position no matter how it got there — which is what lets the
			 * restore slide simply park it below and come up. */
			if (anim->hide_at_end) {
				wlr_scene_node_set_position(&toplevel->scene_tree->node,
					anim->from_x, anim->from_y);
				wlr_scene_node_set_enabled(&toplevel->scene_tree->node, false);
			} else {
				wlr_scene_node_set_position(&toplevel->scene_tree->node,
					anim->to_x, anim->to_y);
			}
			anim_remove(anim);
			continue;
		}

		/* ease-out cubic: quick off the mark, settling gently. Written out as a
		 * multiplication rather than pow() so this file needs no libm. */
		double u = 1.0 - t;
		double eased = 1.0 - u * u * u;
		x = (int)(anim->from_x + (anim->to_x - anim->from_x) * eased);
		y = (int)(anim->from_y + (anim->to_y - anim->from_y) * eased);
		wlr_scene_node_set_position(&toplevel->scene_tree->node, x, y);
		remaining++;
	}

	wl_event_source_timer_update(server->anim_timer,
		remaining > 0 ? ANIM_TICK_MS : 0);
	return 0;
}

/* Minimize or restore a window. wlroots 0.20 has no set_minimized(), so hiding
 * the scene node is the whole of it — the client keeps its mapped surface and
 * is never told. Minimized windows stay on `toplevels`, which is what makes
 * Alt+F2 a restore gesture. */
static void toplevel_set_minimized(struct perennis_toplevel *toplevel,
		bool minimized) {
	if (toplevel->minimized == minimized) {
		return;
	}
	toplevel->minimized = minimized;
	if (toplevel->handle != NULL) {
		wlr_foreign_toplevel_handle_v1_set_minimized(toplevel->handle, minimized);
	}

	/* Minimizing slides the window down out of sight, restoring slides it back
	 * up into place — the same distance, so the pair reads as one motion. A
	 * minimized window is left disabled; only the slide that brings it back
	 * turns it on again. */
	struct wlr_scene_node *node = &toplevel->scene_tree->node;
	if (minimized) {
		anim_start(toplevel, node->x, node->y + ANIM_SLIDE_PX, true);
	} else {
		int rest_x = node->x, rest_y = node->y;
		if (toplevel->anim != NULL && toplevel->anim->hide_at_end) {
			/* Still on its way out — a restore can land inside those 150ms. The
			 * outgoing slide remembers where the window belongs, and coming
			 * back up from where it got to reads better than snapping down. */
			rest_x = toplevel->anim->from_x;
			rest_y = toplevel->anim->from_y;
		} else {
			/* Fully hidden: a minimized window sits at its resting position, so
			 * it needs to be put back down before there is anywhere to rise
			 * from. */
			wlr_scene_node_set_position(node, rest_x, rest_y + ANIM_SLIDE_PX);
		}
		wlr_scene_node_set_enabled(node, true);
		anim_start(toplevel, rest_x, rest_y, false);
	}

	/* A hidden window cannot hold the keyboard; hand it to something still
	 * visible, or drop it entirely if nothing is left. */
	struct perennis_server *server = toplevel->server;
	struct wlr_seat *seat = server->seat;
	if (minimized && seat->keyboard_state.focused_surface ==
			toplevel->xdg_toplevel->base->surface) {
		struct perennis_toplevel *next = NULL;
		struct perennis_toplevel *tl;
		wl_list_for_each(tl, &server->toplevels, link) {
			if (!tl->minimized && tl != toplevel) {
				next = tl;
			}
		}
		/* 놓는 일은 unfocus_toplevel()이 한다 — 같은 일을 세 곳에서
		 * 손으로 적으면 셸에 알리는 것을 또 빠뜨린다 (닫힐 때가 그랬다).
		 * 놓은 뒤에야 다음 창을 올린다: focus_toplevel()은 지금 포커스된
		 * 표면을 보고 물러나므로 순서가 뒤집히면 아무 일도 안 일어난다. */
		unfocus_toplevel(server);
		if (next != NULL) {
			focus_toplevel(next);
		}
	}

	/* The protocol requires an answer to every state request. */
	wlr_xdg_surface_schedule_configure(toplevel->xdg_toplevel->base);
}

/* A click on the window's tile in the Dock. Focus is all it takes: a minimized
 * window comes back on the way in (see focus_toplevel), which is the point. */
static void foreign_toplevel_request_activate(struct wl_listener *listener,
		void *data) {
	struct perennis_toplevel *toplevel =
		wl_container_of(listener, toplevel, foreign_activate);
	focus_toplevel(toplevel);
}

static void foreign_toplevel_request_close(struct wl_listener *listener,
		void *data) {
	struct perennis_toplevel *toplevel =
		wl_container_of(listener, toplevel, foreign_close);
	wlr_xdg_toplevel_send_close(toplevel->xdg_toplevel);
}

/* The shell asking to hide or show a window (the app menu's Hide / Show All).
 * Only a client's protocol request emits these — our own
 * wlr_foreign_toplevel_handle_v1_set_minimized/maximized (which announce the
 * state to the shell) do not, so there is no echo back to us. */
static void foreign_toplevel_request_minimize(struct wl_listener *listener,
		void *data) {
	struct perennis_toplevel *toplevel =
		wl_container_of(listener, toplevel, foreign_minimize);
	struct wlr_foreign_toplevel_handle_v1_minimized_event *event = data;
	toplevel_set_minimized(toplevel, event->minimized);
}

static void foreign_toplevel_request_maximize(struct wl_listener *listener,
		void *data) {
	struct perennis_toplevel *toplevel =
		wl_container_of(listener, toplevel, foreign_maximize);
	struct wlr_foreign_toplevel_handle_v1_maximized_event *event = data;
	toplevel_set_maximized(toplevel, event->maximized);
}

static void foreign_toplevel_set_title(struct wl_listener *listener, void *data) {
	struct perennis_toplevel *toplevel =
		wl_container_of(listener, toplevel, set_title);
	if (toplevel->handle != NULL) {
		wlr_foreign_toplevel_handle_v1_set_title(toplevel->handle,
			toplevel->xdg_toplevel->title);
	}
}

static void foreign_toplevel_set_app_id(struct wl_listener *listener, void *data) {
	struct perennis_toplevel *toplevel =
		wl_container_of(listener, toplevel, set_app_id);
	if (toplevel->handle != NULL) {
		wlr_foreign_toplevel_handle_v1_set_app_id(toplevel->handle,
			toplevel->xdg_toplevel->app_id);
	}
}

/* Our perennis_toplevel for an xdg_toplevel, or NULL before its scene node
 * exists. Reached through the surface tree, whose parent is the window. */
static struct perennis_toplevel *toplevel_from_xdg(
		struct wlr_xdg_toplevel *xdg_toplevel) {
	struct wlr_scene_tree *surface_tree = xdg_toplevel->base->data;
	if (surface_tree == NULL || surface_tree->node.parent == NULL) {
		return NULL;
	}
	return surface_tree->node.parent->node.data;
}

/* Build the titlebar nodes. They start disabled — a window only gets a bar once
 * its xdg-decoration object asks for one. */
static void toplevel_titlebar_create(struct perennis_toplevel *toplevel) {
	toplevel->titlebar = wlr_scene_tree_create(toplevel->scene_tree);
	toplevel->titlebar_bar = wlr_scene_rect_create(toplevel->titlebar,
		0, TITLEBAR_H, titlebar_color);
	for (int i = 0; i < 3; i++) {
		struct wlr_scene_rect *button = wlr_scene_rect_create(toplevel->titlebar,
			TITLEBAR_BTN, TITLEBAR_BTN, titlebar_button_colors[i]);
		/* 지름의 절반을 반경으로 주면 원이 된다 (scenefx가 안티에일리어싱까지
		 * 해준다). 정사각형 rect를 그대로 두면 macOS 트래픽 라이트와 달라진다. */
		wlr_scene_rect_set_corner_radius(button, TITLEBAR_BTN / 2);
		wlr_scene_node_set_position(&button->node, titlebar_button_x(i),
			TITLEBAR_BTN_TOP);
	}
	wlr_scene_node_set_enabled(&toplevel->titlebar->node, false);
}

/* Show or hide the titlebar. The client is never resized for this: the bar sits
 * above the surface inside the window, so a decorated window is simply
 * TITLEBAR_H taller than its contents. */
static void toplevel_set_titlebar(struct perennis_toplevel *toplevel, bool shown) {
	if ((toplevel->titlebar_height != 0) == shown) {
		return;
	}
	toplevel->titlebar_height = shown ? TITLEBAR_H : 0;
	wlr_scene_node_set_enabled(&toplevel->titlebar->node, shown);
	wlr_scene_node_set_position(&toplevel->surface_tree->node, 0,
		toplevel->titlebar_height);
	/* Who carries the window's top curve has just changed. */
	toplevel_apply_corners(toplevel);
}

/* The decoration object a client created for this toplevel, if any. Found
 * through the manager's list rather than a back-pointer on the toplevel, so
 * neither side can dangle when the other is destroyed. */
static struct perennis_decoration *decoration_for(struct perennis_server *server,
		struct wlr_xdg_toplevel *xdg_toplevel) {
	struct wlr_xdg_toplevel_decoration_v1 *deco;
	wl_list_for_each(deco, &server->decoration_manager->decorations, link) {
		if (deco->toplevel == xdg_toplevel) {
			return deco->data;
		}
	}
	return NULL;
}

static void decoration_apply_mode(struct perennis_decoration *decoration) {
	struct wlr_xdg_toplevel_decoration_v1 *deco = decoration->decoration;
	/* We always take the title bar, even when the client would rather draw its
	 * own: one look for every window beats a mix. Asking for CLIENT_SIDE is a
	 * preference, not a refusal — the protocol gives the compositor the last
	 * word — and a client that gets SERVER_SIDE drops its own frame. */
	struct perennis_toplevel *toplevel = toplevel_from_xdg(deco->toplevel);
	if (toplevel != NULL) {
		toplevel_set_titlebar(toplevel, true);
	}
	if (decoration->mode_sent) {
		return;
	}
	/* set_mode() schedules a configure, and wlroots asserts if that happens
	 * before the surface has committed once — which is exactly when clients
	 * ask for their decoration. The initial commit calls us back. */
	if (!deco->toplevel->base->initialized) {
		return;
	}
	wlr_xdg_toplevel_decoration_v1_set_mode(deco,
		WLR_XDG_TOPLEVEL_DECORATION_V1_MODE_SERVER_SIDE);
	decoration->mode_sent = true;
}

static void decoration_request_mode(struct wl_listener *listener, void *data) {
	struct perennis_decoration *decoration =
		wl_container_of(listener, decoration, request_mode);
	decoration_apply_mode(decoration);
}

static void decoration_destroy(struct wl_listener *listener, void *data) {
	struct perennis_decoration *decoration =
		wl_container_of(listener, decoration, destroy);
	wl_list_remove(&decoration->request_mode.link);
	wl_list_remove(&decoration->destroy.link);
	free(decoration);
}

static void server_new_xdg_decoration(struct wl_listener *listener, void *data) {
	/* A client asking who draws its title bar. The answer usually cannot be
	 * sent yet — see decoration_apply_mode() — so this mostly sets up the
	 * bookkeeping and lets the toplevel's commit finish the job. */
	struct wlr_xdg_toplevel_decoration_v1 *deco = data;
	struct perennis_decoration *decoration = calloc(1, sizeof(*decoration));
	decoration->decoration = deco;
	deco->data = decoration;

	decoration->request_mode.notify = decoration_request_mode;
	wl_signal_add(&deco->events.request_mode, &decoration->request_mode);
	decoration->destroy.notify = decoration_destroy;
	wl_signal_add(&deco->events.destroy, &decoration->destroy);

	decoration_apply_mode(decoration);
}


static void server_new_xdg_toplevel(struct wl_listener *listener, void *data) {
	/* This event is raised when a client creates a new toplevel (application window). */
	struct perennis_server *server = wl_container_of(listener, server, new_xdg_toplevel);
	struct wlr_xdg_toplevel *xdg_toplevel = data;

	/* Allocate a perennis_toplevel for this surface */
	struct perennis_toplevel *toplevel = calloc(1, sizeof(*toplevel));
	toplevel->server = server;
	toplevel->xdg_toplevel = xdg_toplevel;
	/* The window is a wrapper tree holding a titlebar and the client surface,
	 * so decorations belong to the same node everything else moves around.
	 * Popups hang off the surface tree, which is where their coordinates are
	 * relative to. */
	toplevel->scene_tree = wlr_scene_tree_create(server->toplevel_tree);
	toplevel->scene_tree->node.data = toplevel;
	toplevel->surface_tree = wlr_scene_xdg_surface_create(
		toplevel->scene_tree, xdg_toplevel->base);
	xdg_toplevel->base->data = toplevel->surface_tree;
	toplevel_titlebar_create(toplevel);

	/* Advertise the window to the shell. wlroots only carries the state; every
	 * field the shell sees is put there by us. */
	toplevel->handle =
		wlr_foreign_toplevel_handle_v1_create(server->foreign_toplevels);

	/* Place it inside the area the shell's bar leaves free, on the output the
	 * pointer is on so it opens where the user is looking. */
	struct wlr_output *output = cursor_output(server);
	if (output != NULL) {
		struct wlr_box usable = output_usable_area(server, output);
		wlr_scene_node_set_position(&toplevel->scene_tree->node,
			usable.x, usable.y);
	}

	/* Listen to the various events it can emit */
	toplevel->map.notify = xdg_toplevel_map;
	wl_signal_add(&xdg_toplevel->base->surface->events.map, &toplevel->map);
	toplevel->unmap.notify = xdg_toplevel_unmap;
	wl_signal_add(&xdg_toplevel->base->surface->events.unmap, &toplevel->unmap);
	toplevel->commit.notify = xdg_toplevel_commit;
	wl_signal_add(&xdg_toplevel->base->surface->events.commit, &toplevel->commit);

	toplevel->destroy.notify = xdg_toplevel_destroy;
	wl_signal_add(&xdg_toplevel->events.destroy, &toplevel->destroy);

	/* cotd */
	toplevel->request_move.notify = xdg_toplevel_request_move;
	wl_signal_add(&xdg_toplevel->events.request_move, &toplevel->request_move);
	toplevel->request_resize.notify = xdg_toplevel_request_resize;
	wl_signal_add(&xdg_toplevel->events.request_resize, &toplevel->request_resize);
	toplevel->request_maximize.notify = xdg_toplevel_request_maximize;
	wl_signal_add(&xdg_toplevel->events.request_maximize, &toplevel->request_maximize);
	toplevel->request_minimize.notify = xdg_toplevel_request_minimize;
	wl_signal_add(&xdg_toplevel->events.request_minimize, &toplevel->request_minimize);
	toplevel->request_fullscreen.notify = xdg_toplevel_request_fullscreen;
	wl_signal_add(&xdg_toplevel->events.request_fullscreen, &toplevel->request_fullscreen);

	/* What the shell asks of the window (Dock clicks), and what we tell it. */
	toplevel->foreign_activate.notify = foreign_toplevel_request_activate;
	wl_signal_add(&toplevel->handle->events.request_activate,
		&toplevel->foreign_activate);
	toplevel->foreign_close.notify = foreign_toplevel_request_close;
	wl_signal_add(&toplevel->handle->events.request_close, &toplevel->foreign_close);
	toplevel->foreign_minimize.notify = foreign_toplevel_request_minimize;
	wl_signal_add(&toplevel->handle->events.request_minimize,
		&toplevel->foreign_minimize);
	toplevel->foreign_maximize.notify = foreign_toplevel_request_maximize;
	wl_signal_add(&toplevel->handle->events.request_maximize,
		&toplevel->foreign_maximize);
	toplevel->set_title.notify = foreign_toplevel_set_title;
	wl_signal_add(&xdg_toplevel->events.set_title, &toplevel->set_title);
	toplevel->set_app_id.notify = foreign_toplevel_set_app_id;
	wl_signal_add(&xdg_toplevel->events.set_app_id, &toplevel->set_app_id);
}

static void xdg_popup_commit(struct wl_listener *listener, void *data) {
	/* Called when a new surface state is committed. */
	struct perennis_popup *popup = wl_container_of(listener, popup, commit);

	if (popup->xdg_popup->base->initial_commit) {
		/* When an xdg_surface performs an initial commit, the compositor must
		 * reply with a configure so the client can map the surface.
		 * perennis sends an empty configure. A more sophisticated compositor
		 * might change an xdg_popup's geometry to ensure it's not positioned
		 * off-screen, for example. */
		wlr_xdg_surface_schedule_configure(popup->xdg_popup->base);
	}
}

static void xdg_popup_destroy(struct wl_listener *listener, void *data) {
	/* Called when the xdg_popup is destroyed. */
	struct perennis_popup *popup = wl_container_of(listener, popup, destroy);

	wl_list_remove(&popup->commit.link);
	wl_list_remove(&popup->destroy.link);

	free(popup);
}

static void server_new_xdg_popup(struct wl_listener *listener, void *data) {
	/* This event is raised when a client creates a new popup. */
	struct wlr_xdg_popup *xdg_popup = data;

	struct perennis_popup *popup = calloc(1, sizeof(*popup));
	popup->xdg_popup = xdg_popup;

	/* We must add xdg popups to the scene graph so they get rendered. The
	 * wlroots scene graph provides a helper for this, but to use it we must
	 * provide the proper parent scene node of the xdg popup. To enable this,
	 * we always set the user data field of xdg_surfaces to the corresponding
	 * scene node. */
	struct wlr_xdg_surface *parent = wlr_xdg_surface_try_from_wlr_surface(xdg_popup->parent);
	assert(parent != NULL);
	struct wlr_scene_tree *parent_tree = parent->data;
	xdg_popup->base->data = wlr_scene_xdg_surface_create(parent_tree, xdg_popup->base);

	popup->commit.notify = xdg_popup_commit;
	wl_signal_add(&xdg_popup->base->surface->events.commit, &popup->commit);

	popup->destroy.notify = xdg_popup_destroy;
	wl_signal_add(&xdg_popup->events.destroy, &popup->destroy);
}

static void layer_surface_handle_commit(
		struct wl_listener *listener, void *data) {
	struct perennis_layer_surface *layer_surface =
		wl_container_of(listener, layer_surface, surface_commit);
	struct wlr_layer_surface_v1 *wlr_layer_surface = layer_surface->layer_surface;

	/* Only the initial commit is configured: wlroots asserts the surface is
	 * initialized before configure, and re-configuring on every commit loops. */
	if (!wlr_layer_surface->initial_commit) {
		return;
	}

	struct wlr_output *output = wlr_layer_surface->output;
	if (output == NULL) {
		return;
	}

	struct wlr_box full_area = {0};
	wlr_output_effective_resolution(output, &full_area.width, &full_area.height);
	struct wlr_box usable_area = full_area;
	wlr_scene_layer_surface_v1_configure(layer_surface->scene, &full_area,
		&usable_area);
}

static void layer_surface_handle_destroy(
		struct wl_listener *listener, void *data) {
	struct perennis_layer_surface *layer_surface =
		wl_container_of(listener, layer_surface, destroy);
	wl_list_remove(&layer_surface->surface_commit.link);
	wl_list_remove(&layer_surface->map.link);
	wl_list_remove(&layer_surface->unmap.link);
	wl_list_remove(&layer_surface->destroy.link);
	wl_list_remove(&layer_surface->link);
	free(layer_surface);
}

static void layer_surface_handle_map(
		struct wl_listener *listener, void *data) {
	struct perennis_layer_surface *layer_surface =
		wl_container_of(listener, layer_surface, map);

	/* 셸의 배경화면이 BACKGROUND 레이어에 매핑됐다. 이 순간부터 화면을 셸이
	 * 덮으므로 겹쳐 둘 이유가 없다 — 다만 최소 표시 시간은 채운다. */
	if (layer_surface->layer_surface->current.layer ==
			ZWLR_LAYER_SHELL_V1_LAYER_BACKGROUND) {
		loading_background_mapped(layer_surface->server);
	}

	/* An exclusive layer surface (e.g. a launcher) grabs the keyboard. */
	if (layer_surface->layer_surface->current.keyboard_interactive ==
			ZWLR_LAYER_SURFACE_V1_KEYBOARD_INTERACTIVITY_EXCLUSIVE) {
		focus_layer_surface(layer_surface);
	}
}

static void layer_surface_handle_unmap(
		struct wl_listener *listener, void *data) {
	struct perennis_layer_surface *layer_surface =
		wl_container_of(listener, layer_surface, unmap);
	struct wlr_seat *seat = layer_surface->server->seat;
	if (seat->keyboard_state.focused_surface ==
			layer_surface->layer_surface->surface) {
		wlr_seat_keyboard_notify_clear_focus(seat);
	}
}

static void server_new_layer_surface(struct wl_listener *listener, void *data) {
	struct perennis_server *server =
		wl_container_of(listener, server, new_layer_surface);
	struct wlr_layer_surface_v1 *wlr_layer_surface = data;

	/* The client may not have picked an output; use the one under the pointer. */
	if (wlr_layer_surface->output == NULL) {
		wlr_layer_surface->output = cursor_output(server);
	}

	struct perennis_layer_surface *layer_surface =
		calloc(1, sizeof(*layer_surface));
	layer_surface->server = server;
	layer_surface->layer_surface = wlr_layer_surface;
	/* current.layer is already set when new_surface is emitted, so the surface
	 * can go straight into its own layer's tree. */
	layer_surface->scene = wlr_scene_layer_surface_v1_create(
		server->layer_trees[wlr_layer_surface->current.layer],
		wlr_layer_surface);
	wlr_layer_surface->data = layer_surface;
	wl_list_insert(&server->layer_surfaces, &layer_surface->link);

	layer_surface->surface_commit.notify = layer_surface_handle_commit;
	wl_signal_add(&wlr_layer_surface->surface->events.commit,
		&layer_surface->surface_commit);
	layer_surface->map.notify = layer_surface_handle_map;
	wl_signal_add(&wlr_layer_surface->surface->events.map,
		&layer_surface->map);
	layer_surface->unmap.notify = layer_surface_handle_unmap;
	wl_signal_add(&wlr_layer_surface->surface->events.unmap,
		&layer_surface->unmap);
	layer_surface->destroy.notify = layer_surface_handle_destroy;
	wl_signal_add(&wlr_layer_surface->events.destroy, &layer_surface->destroy);
}

/* 앱이 자기 창의 메뉴가 어느 D-Bus 객체에 있는지 알려주는 통로 (KDE appmenu).
 *
 * Wayland에는 이걸 알려주는 표준 프로토콜이 없다. KWin만 구현해 둔 것을 Perennis가
 * 따라 구현한다 — 컴포지터라서 surface를 창과 짝지을 수 있기 때문에 가능하다.
 *
 * 방향에 주의: 앱이 자기 주소를 **알려주는** 것이지 우리가 물어보는 게 아니다.
 * 프로토콜에 이벤트가 하나도 없어서 받은 주소를 셸에 밀어줄 길이 없다 —
 * 그건 perennis-appmenu 프로토콜이 맡는다. */

static struct perennis_toplevel *toplevel_for_surface(struct perennis_server *server,
		struct wlr_surface *surface) {
	/* The surface handed to create() is the xdg base surface, which is exactly
	 * what focused_toplevel() compares against. */
	struct perennis_toplevel *toplevel;
	wl_list_for_each(toplevel, &server->toplevels, link) {
		if (toplevel->xdg_toplevel->base->surface == surface) {
			return toplevel;
		}
	}
	return NULL;
}

/* Pair an appmenu object with its window, from the appmenu object's side.
 *
 * create() comes first, before the window exists: Qt sends it while the surface
 * still has no xdg_toplevel role (measured — the log shows role=xdg_surface with
 * a window count of zero), so this finds nothing then. It is worth calling
 * anyway for the other order: a window that is already focused when a client
 * finally names its menu. */
static void appmenu_bind_toplevel(struct perennis_server *server,
		struct perennis_appmenu *appmenu) {
	if (appmenu->surface == NULL) {
		return;
	}
	struct perennis_toplevel *toplevel = toplevel_for_surface(server, appmenu->surface);
	if (toplevel == NULL) {
		return;
	}
	appmenu->toplevel = toplevel;
	toplevel->appmenu = appmenu;
}

/* Pair a window with its appmenu object, from the window's side.
 *
 * This has to happen in focus_toplevel(): that is what puts a window on
 * server->toplevels, so toplevel_for_surface() cannot find a window before it is
 * focused. Pairing when the window is created therefore never worked — the list
 * was still empty. The two orders end up here instead: an address that arrived
 * before the window is picked up on the first focus, and a window that appears
 * before the address is picked up by appmenu_bind_toplevel when set_address
 * finally arrives. */
static void appmenu_bind_window(struct perennis_toplevel *toplevel) {
	if (toplevel->appmenu != NULL) {
		return;
	}
	struct perennis_appmenu *appmenu;
	wl_list_for_each(appmenu, &toplevel->server->appmenus, link) {
		if (appmenu->surface == toplevel->xdg_toplevel->base->surface) {
			appmenu->toplevel = toplevel;
			toplevel->appmenu = appmenu;
			return;
		}
	}
}

static void appmenu_destroy(struct perennis_appmenu *appmenu) {
	if (appmenu->toplevel != NULL && appmenu->toplevel->appmenu == appmenu) {
		appmenu->toplevel->appmenu = NULL;
	}
	if (appmenu->surface != NULL) {
		wl_list_remove(&appmenu->surface_destroy.link);
	}
	wl_list_remove(&appmenu->link);
	free(appmenu->service);
	free(appmenu->path);
	free(appmenu);
}

static void appmenu_surface_destroy(struct wl_listener *listener, void *data) {
	(void)data;
	struct perennis_appmenu *appmenu =
		wl_container_of(listener, appmenu, surface_destroy);
	/* The window is going away. Drop the object's link to it so a later
	 * set_address cannot reach freed memory; the resource itself is the client's
	 * to release, and it may outlive the surface. */
	wl_list_remove(&appmenu->surface_destroy.link);
	if (appmenu->toplevel != NULL && appmenu->toplevel->appmenu == appmenu) {
		appmenu->toplevel->appmenu = NULL;
	}
	appmenu->surface = NULL;
	appmenu->toplevel = NULL;
}

static void appmenu_handle_destroy(struct wl_resource *resource) {
	struct perennis_appmenu *appmenu = wl_resource_get_user_data(resource);
	if (appmenu != NULL) {
		appmenu_destroy(appmenu);
	}
}

static void appmenu_handle_set_address(struct wl_client *client,
		struct wl_resource *resource, const char *service_name,
		const char *object_path) {
	(void)client;
	struct perennis_appmenu *appmenu = wl_resource_get_user_data(resource);
	if (appmenu == NULL) {
		/* The window died before the address arrived. */
		return;
	}
	free(appmenu->service);
	free(appmenu->path);
	appmenu->service = strdup(service_name);
	appmenu->path = strdup(object_path);
	wlr_log(WLR_DEBUG, "appmenu: set_address %s %s", service_name, object_path);
	/* The window may already be the focused one — this is the usual order for
	 * Qt, which names its menu before the window is mapped. */
	appmenu_notify_active(appmenu->server);
}

static void appmenu_handle_release(struct wl_client *client,
		struct wl_resource *resource) {
	wl_resource_destroy(resource);
}

static const struct org_kde_kwin_appmenu_interface appmenu_impl = {
	.set_address = appmenu_handle_set_address,
	.release = appmenu_handle_release,
};

static void appmenu_manager_handle_create(struct wl_client *client,
		struct wl_resource *resource, uint32_t id, struct wl_resource *surface_resource) {
	struct perennis_server *server = wl_resource_get_user_data(resource);
	struct wlr_surface *surface = wlr_surface_from_resource(surface_resource);

	/* Logged unconditionally: whether clients even send create() is the first
	 * thing to check when no menu shows up, and it is otherwise invisible. The
	 * pid tells "an app asked" apart from "our own shell asked", and the role
	 * says which surface kind arrived. */
	pid_t pid = 0;
	uid_t uid = 0;
	gid_t gid = 0;
	wl_client_get_credentials(client, &pid, &uid, &gid);
	(void)uid;
	(void)gid;
	wlr_log(WLR_DEBUG, "appmenu: create from pid %d (role=%s, windows=%d)",
		(int)pid,
		surface != NULL && surface->role != NULL ? surface->role->name : "(none)",
		wl_list_length(&server->toplevels));

	struct perennis_appmenu *appmenu = calloc(1, sizeof(*appmenu));
	appmenu->server = server;
	appmenu->surface = surface;
	/* The client owns this resource until it releases it, so the object has to
	 * survive on its own — the window it is waiting for may never appear. */
	wl_list_insert(&server->appmenus, &appmenu->link);

	struct wl_resource *appmenu_resource = wl_resource_create(client,
		&org_kde_kwin_appmenu_interface, wl_resource_get_version(resource), id);
	appmenu->resource = appmenu_resource;
	wl_resource_set_implementation(appmenu_resource, &appmenu_impl, appmenu,
		appmenu_handle_destroy);

	/* A window closing while its appmenu is alive must not leave the object
	 * pointing at freed memory. */
	if (surface != NULL) {
		appmenu->surface_destroy.notify = appmenu_surface_destroy;
		wl_signal_add(&surface->events.destroy, &appmenu->surface_destroy);
	}
	appmenu_bind_toplevel(server, appmenu);
}

static void appmenu_manager_handle_release(struct wl_client *client,
		struct wl_resource *resource) {
	wl_resource_destroy(resource);
}

static const struct org_kde_kwin_appmenu_manager_interface appmenu_manager_impl = {
	.create = appmenu_manager_handle_create,
	.release = appmenu_manager_handle_release,
};

/* Telling the shell where the focused window's menu is (protocol/perennis-appmenu-v1.xml).
 *
 * This exists only because the KDE protocol has no events: set_address arrives,
 * we store it, and there is no way to pass it on. So Perennis advertises a second
 * interface of its own, and the shell binds that one instead. */

struct perennis_appmenu_shell {
	struct wl_resource *resource;
	struct wl_list link;
};

static void appmenu_shell_send(struct perennis_appmenu_shell *shell,
		struct perennis_server *server) {
	struct perennis_toplevel *toplevel = focused_toplevel(server);
	struct perennis_appmenu *appmenu = toplevel != NULL ? toplevel->appmenu : NULL;
	/* Empty means "no menu". Nothing focused and "focused but no address yet"
	 * are the same to the shell, so they are the same on the wire. */
	const char *service = "";
	const char *path = "";
	if (appmenu != NULL && appmenu->service != NULL && appmenu->path != NULL) {
		service = appmenu->service;
		path = appmenu->path;
	}
	wlr_log(WLR_DEBUG, "appmenu: -> shell service='%s' path='%s'", service, path);
	perennis_appmenu_v1_send_menu_changed(shell->resource, service, path);
}

static void appmenu_notify_active(struct perennis_server *server) {
	struct perennis_appmenu_shell *shell;
	wl_list_for_each(shell, &server->appmenu_shells, link) {
		appmenu_shell_send(shell, server);
	}
}

static void appmenu_shell_handle_destroy(struct wl_resource *resource) {
	struct perennis_appmenu_shell *shell = wl_resource_get_user_data(resource);
	if (shell == NULL) {
		return;
	}
	wl_list_remove(&shell->link);
	free(shell);
}

static void appmenu_shell_bind(struct wl_client *client, void *data,
		uint32_t version, uint32_t id) {
	struct perennis_server *server = data;
	struct wl_resource *resource = wl_resource_create(client,
		&perennis_appmenu_v1_interface, version, id);
	if (resource == NULL) {
		wl_client_post_no_memory(client);
		return;
	}
	wlr_log(WLR_DEBUG, "appmenu: shell bound (v%u)", version);
	struct perennis_appmenu_shell *shell = calloc(1, sizeof(*shell));
	shell->resource = resource;
	wl_list_insert(&server->appmenu_shells, &shell->link);
	wl_resource_set_implementation(resource, NULL, shell, appmenu_shell_handle_destroy);
	/* A shell that starts after a window is already focused would otherwise
	 * have to wait for the next focus change to learn what is in front. */
	appmenu_shell_send(shell, server);
}

static void appmenu_bind(struct wl_client *client, void *data, uint32_t version,
		uint32_t id) {
	/* Firefox binds with MIN(version, 2) and calls the manager's release(),
	 * which only exists in v2 — advertising 1 would make that a protocol error. */
	struct wl_resource *resource = wl_resource_create(client,
		&org_kde_kwin_appmenu_manager_interface, version, id);
	wl_resource_set_implementation(resource, &appmenu_manager_impl, data, NULL);
}

/* 셸이 "세션을 끝내라"고 요청하는 통로 (protocol/perennis-session-v1.xml).
 *
 * 방향이 appmenu와 반대다 — 저쪽은 컴포지터가 셸에 밀어주는 이벤트뿐이고,
 * 이쪽은 셸이 보내는 요청뿐이다. 그래서 appmenu_shells 같은 리스트를 두지
 * 않는다: 컴포지터가 셸로 보낼 것이 없으므로 클라이언트별로 들고 있을 상태가
 * 없다.
 *
 * 이 요청이 있어야 하는 이유: 컴포지터를 끝내는 일은 컴포지터만 할 수 있다.
 * 셸이 할 수 있는 것은 pkill로 프로세스를 죽이는 것뿐인데, 그러면 앱이 저장할
 * 틈도 없이 연결이 끊긴다. */
static void session_handle_logout(struct wl_client *client,
		struct wl_resource *resource) {
	(void)client;
	struct perennis_server *server = wl_resource_get_user_data(resource);
	if (server->logout_pending) {
		return;
	}
	wlr_log(WLR_INFO, "session: logout requested (windows=%d)",
		wl_list_length(&server->toplevels));

	/* Ask every window to close, rather than pulling the display out from under
	 * them: this is the chance to save that pkill never gave. */
	struct perennis_toplevel *toplevel;
	wl_list_for_each(toplevel, &server->toplevels, link) {
		wlr_xdg_toplevel_send_close(toplevel->xdg_toplevel);
	}

	/* Nothing to wait for. */
	if (wl_list_empty(&server->toplevels)) {
		wl_display_terminate(server->wl_display);
		return;
	}
	server->logout_pending = true;
	wl_event_source_timer_update(server->logout_timer, LOGOUT_TIMEOUT_MS);
}

static const struct perennis_session_v1_interface session_impl = {
	.logout = session_handle_logout,
};

static void session_bind(struct wl_client *client, void *data, uint32_t version,
		uint32_t id) {
	struct wl_resource *resource = wl_resource_create(client,
		&perennis_session_v1_interface, version, id);
	if (resource == NULL) {
		wl_client_post_no_memory(client);
		return;
	}
	wlr_log(WLR_DEBUG, "session: shell bound (v%u)", version);
	wl_resource_set_implementation(resource, &session_impl, data, NULL);
}

/* A window left; if it was the last one, the logout it was waiting on is done.
 * Called from xdg_toplevel_unmap, the only place a window leaves the list. */
static void session_logout_check(struct perennis_server *server) {
	if (!server->logout_pending || !wl_list_empty(&server->toplevels)) {
		return;
	}
	wlr_log(WLR_INFO, "session: every window closed, logging out");
	wl_display_terminate(server->wl_display);
}

/* The other way a logout ends: we stopped waiting. See LOGOUT_TIMEOUT_MS. */
static int session_logout_timeout(void *data) {
	struct perennis_server *server = data;
	wlr_log(WLR_INFO, "session: logout timed out, %d window(s) never closed",
		wl_list_length(&server->toplevels));
	wl_display_terminate(server->wl_display);
	return 0;
}

int main(int argc, char *argv[]) {
	wlr_log_init(WLR_DEBUG, NULL);
	char *startup_cmd = NULL;

	int c;
	while ((c = getopt(argc, argv, "s:h")) != -1) {
		switch (c) {
		case 's':
			startup_cmd = optarg;
			break;
		default:
			printf("Usage: %s [-s startup command]\n", argv[0]);
			return 0;
		}
	}
	if (optind < argc) {
		printf("Usage: %s [-s startup command]\n", argv[0]);
		return 0;
	}

	struct perennis_server server = {0};
	/* The Wayland display is managed by libwayland. It handles accepting
	 * clients from the Unix socket, managing Wayland globals, and so on. */
	server.wl_display = wl_display_create();
	/* The backend is a wlroots feature which abstracts the underlying input and
	 * output hardware. The autocreate option will choose the most suitable
	 * backend based on the current environment, such as opening an X11 window
	 * if an X11 server is running. */
	server.backend = wlr_backend_autocreate(wl_display_get_event_loop(server.wl_display), NULL);
	if (server.backend == NULL) {
		wlr_log(WLR_ERROR, "failed to create wlr_backend");
		return 1;
	}

	/* scenefx의 렌더러를 쓴다 — scene API가 반경·블러를 그리려면 이 렌더러가
	 * 필요하다. WLR_RENDERER 등으로 렌더러를 고르던 동작은 없어진다. */
	server.renderer = fx_renderer_create(server.backend);
	if (server.renderer == NULL) {
		wlr_log(WLR_ERROR, "failed to create wlr_renderer");
		return 1;
	}

	wlr_renderer_init_wl_display(server.renderer, server.wl_display);

	/* Autocreates an allocator for us.
	 * The allocator is the bridge between the renderer and the backend. It
	 * handles the buffer creation, allowing wlroots to render onto the
	 * screen */
	server.allocator = wlr_allocator_autocreate(server.backend,
		server.renderer);
	if (server.allocator == NULL) {
		wlr_log(WLR_ERROR, "failed to create wlr_allocator");
		return 1;
	}

	/* This creates some hands-off wlroots interfaces. The compositor is
	 * necessary for clients to allocate surfaces, the subcompositor allows to
	 * assign the role of subsurfaces to surfaces and the data device manager
	 * handles the clipboard. Each of these wlroots interfaces has room for you
	 * to dig your fingers in and play with their behavior if you want. Note that
	 * the clients cannot set the selection directly without compositor approval,
	 * see the handling of the request_set_selection event below.*/
	wlr_compositor_create(server.wl_display, 5, server.renderer);
	wlr_subcompositor_create(server.wl_display);
	wlr_data_device_manager_create(server.wl_display);

	/* Scaling: viewporter lets a client tell us which part of its buffer to
	 * sample, fractional-scale tells it a non-integer scale to render at (both
	 * HiDPI). wlroots does the per-surface bookkeeping; there is deliberately
	 * no set_scale() call — every output here is 1x, and picking a scale needs
	 * real hardware to look at. */
	wlr_viewporter_create(server.wl_display);
	wlr_fractional_scale_manager_v1_create(server.wl_display, 1);

	wl_list_init(&server.anims);
	server.anim_timer = wl_event_loop_add_timer(
		wl_display_get_event_loop(server.wl_display), anim_tick, &server);
	/* Armed only while a logout is waiting on windows to close themselves. */
	server.logout_timer = wl_event_loop_add_timer(
		wl_display_get_event_loop(server.wl_display), session_logout_timeout,
		&server);

	/* Creates an output layout, which a wlroots utility for working with an
	 * arrangement of screens in a physical layout. */
	server.output_layout = wlr_output_layout_create(server.wl_display);

	/* Capture support: grim (and anything else that screenshots) asks for
	 * screencopy to grab the framebuffer, and for xdg-output to enumerate
	 * outputs and their logical geometry. Without the latter grim prints
	 * "guessing the output layout" and guesses — right today with one output at
	 * scale 1, wrong the moment either changes. This must come after the layout
	 * exists, and neither manager needs a listener, so there is nothing to
	 * remove at teardown. */
	wlr_xdg_output_manager_v1_create(server.wl_display, server.output_layout);
	wlr_screencopy_manager_v1_create(server.wl_display);

	/* Configure a listener to be notified when new outputs are available on the
	 * backend. */
	wl_list_init(&server.outputs);
	server.new_output.notify = server_new_output;
	wl_signal_add(&server.backend->events.new_output, &server.new_output);

	/* Create a scene graph. This is a wlroots abstraction that handles all
	 * rendering and damage tracking. All the compositor author needs to do
	 * is add things that should be rendered to the scene graph at the proper
	 * positions and then call wlr_scene_output_commit() to render a frame if
	 * necessary.
	 */
	server.scene = wlr_scene_create();
	server.scene_layout = wlr_scene_attach_output_layout(server.scene, server.output_layout);

	/* Application windows sit between the background and the panels. Each
	 * layer-shell layer gets its own tree: the background layer renders below
	 * windows (otherwise a full-screen wallpaper hides every window), while
	 * bottom/top/overlay render above them. Sibling trees render in creation
	 * order, so creating them bottom-up in protocol layer order gives the
	 * right stacking. */
	server.layer_trees[ZWLR_LAYER_SHELL_V1_LAYER_BACKGROUND] =
		wlr_scene_tree_create(&server.scene->tree);
	server.toplevel_tree = wlr_scene_tree_create(&server.scene->tree);
	server.layer_trees[ZWLR_LAYER_SHELL_V1_LAYER_BOTTOM] =
		wlr_scene_tree_create(&server.scene->tree);
	server.layer_trees[ZWLR_LAYER_SHELL_V1_LAYER_TOP] =
		wlr_scene_tree_create(&server.scene->tree);
	server.layer_trees[ZWLR_LAYER_SHELL_V1_LAYER_OVERLAY] =
		wlr_scene_tree_create(&server.scene->tree);

	/* 로딩화면은 OVERLAY보다 위에 그려져야 셸이 떠도 가려지지 않는다.
	 * 그래서 OVERLAY 뒤에 전용 트리를 만든다. backend_start 뒤에 출력이
	 * 생기므로 그보다 먼저 준비돼 있어야 한다. */
	server.loading_tree = wlr_scene_tree_create(&server.scene->tree);
	server.loading_visible = true;
	clock_gettime(CLOCK_MONOTONIC, &server.loading_start);
	server.loading_star_buffer = loading_star_buffer_create();
	server.loading_bar_track_buffer = loading_bar_buffer_create(LOADING_BAR_TRACK);
	server.loading_bar_fill_buffer = loading_bar_buffer_create(LOADING_BAR_FILL);
	server.loading_timeout = wl_event_loop_add_timer(
		wl_display_get_event_loop(server.wl_display), loading_timeout_fire,
		&server);
	server.loading_anim = wl_event_loop_add_timer(
		wl_display_get_event_loop(server.wl_display), loading_anim_tick,
		&server);
	/* 배경화면이 안 뜨는 경우에도 검은 화면에 갇히지 않도록 안전 시간을 건다. */
	wl_event_source_timer_update(server.loading_timeout, LOADING_SAFETY_MS);
	wl_event_source_timer_update(server.loading_anim, ANIM_TICK_MS);

	/* Set up xdg-shell version 3. The xdg-shell is a Wayland protocol which is
	 * used for application windows. For more detail on shells, refer to
	 * https://drewdevault.com/2018/07/29/Wayland-shells.html.
	 */
	wl_list_init(&server.toplevels);
	wl_list_init(&server.appmenus);
	wl_list_init(&server.appmenu_shells);
	server.xdg_shell = wlr_xdg_shell_create(server.wl_display, 3);
	server.new_xdg_toplevel.notify = server_new_xdg_toplevel;
	wl_signal_add(&server.xdg_shell->events.new_toplevel, &server.new_xdg_toplevel);
	server.new_xdg_popup.notify = server_new_xdg_popup;
	wl_signal_add(&server.xdg_shell->events.new_popup, &server.new_xdg_popup);
	/* Advertising xdg-decoration is what stops clients from drawing their own
	 * title bars: without it they all fall back to client-side decorations. */
	server.decoration_manager =
		wlr_xdg_decoration_manager_v1_create(server.wl_display);
	server.new_decoration.notify = server_new_xdg_decoration;
	wl_signal_add(&server.decoration_manager->events.new_toplevel_decoration,
		&server.new_decoration);

	/* The shell's window list. Standard protocol, so the Dock is just another
	 * taskbar client and nothing here is Perennis-specific. */
	server.foreign_toplevels =
		wlr_foreign_toplevel_manager_v1_create(server.wl_display);

	/* Layer shell: the protocol desktop UI (top bar, dock, background) uses to
	 * attach to the compositor. */
	wl_list_init(&server.layer_surfaces);
	server.layer_shell = wlr_layer_shell_v1_create(server.wl_display, 4);
	server.new_layer_surface.notify = server_new_layer_surface;
	wl_signal_add(&server.layer_shell->events.new_surface, &server.new_layer_surface);

	/* 앱이 자기 창의 메뉴 주소를 알려주는 통로. 이걸 광고해야 앱이 메뉴를
	 * 내놓는다 — Firefox는 매니저가 없으면 조용히 포기하고, kate는 Qt가
	 * dbusmenu 배선을 미룬다. */
	wl_global_create(server.wl_display, &org_kde_kwin_appmenu_manager_interface,
		2, &server, appmenu_bind);
	/* 그 주소를 셸에 밀어줄 통로. KDE 프로토콜에 이벤트가 없어서 따로 만든다. */
	wl_global_create(server.wl_display, &perennis_appmenu_v1_interface, 1,
		&server, appmenu_shell_bind);
	/* 반대 방향 — 셸이 컴포지터에게 세션을 끝내달라고 요청하는 통로. 로그아웃이
	 * pkill이 아니라 이걸 타야 앱이 저장할 틈을 얻는다. */
	wl_global_create(server.wl_display, &perennis_session_v1_interface, 1,
		&server, session_bind);

	/*
	 * Creates a cursor, which is a wlroots utility for tracking the cursor
	 * image shown on screen.
	 */
	server.cursor = wlr_cursor_create();
	wlr_cursor_attach_output_layout(server.cursor, server.output_layout);

	/* Creates an xcursor manager, another wlroots utility which loads up
	 * Xcursor themes to source cursor images from and makes sure that cursor
	 * images are available at all scale factors on the screen (necessary for
	 * HiDPI support). */
	server.cursor_mgr = wlr_xcursor_manager_create(NULL, 24);

	/*
	 * wlr_cursor *only* displays an image on screen. It does not move around
	 * when the pointer moves. However, we can attach input devices to it, and
	 * it will generate aggregate events for all of them. In these events, we
	 * can choose how we want to process them, forwarding them to clients and
	 * moving the cursor around. More detail on this process is described in
	 * https://drewdevault.com/2018/07/17/Input-handling-in-wlroots.html.
	 *
	 * And more comments are sprinkled throughout the notify functions above.
	 */
	server.cursor_mode = PERENNIS_CURSOR_PASSTHROUGH;
	server.cursor_motion.notify = server_cursor_motion;
	wl_signal_add(&server.cursor->events.motion, &server.cursor_motion);
	server.cursor_motion_absolute.notify = server_cursor_motion_absolute;
	wl_signal_add(&server.cursor->events.motion_absolute,
			&server.cursor_motion_absolute);
	server.cursor_button.notify = server_cursor_button;
	wl_signal_add(&server.cursor->events.button, &server.cursor_button);
	server.cursor_axis.notify = server_cursor_axis;
	wl_signal_add(&server.cursor->events.axis, &server.cursor_axis);
	server.cursor_frame.notify = server_cursor_frame;
	wl_signal_add(&server.cursor->events.frame, &server.cursor_frame);

	/*
	 * Configures a seat, which is a single "seat" at which a user sits and
	 * operates the computer. This conceptually includes up to one keyboard,
	 * pointer, touch, and drawing tablet device. We also rig up a listener to
	 * let us know when new input devices are available on the backend.
	 */
	wl_list_init(&server.keyboards);
	server.new_input.notify = server_new_input;
	wl_signal_add(&server.backend->events.new_input, &server.new_input);
	server.seat = wlr_seat_create(server.wl_display, "seat0");
	server.request_cursor.notify = seat_request_cursor;
	wl_signal_add(&server.seat->events.request_set_cursor,
			&server.request_cursor);
	server.pointer_focus_change.notify = seat_pointer_focus_change;
	wl_signal_add(&server.seat->pointer_state.events.focus_change,
			&server.pointer_focus_change);
	server.request_set_selection.notify = seat_request_set_selection;
	wl_signal_add(&server.seat->events.request_set_selection,
			&server.request_set_selection);

	/* Add a Unix socket to the Wayland display. */
	const char *socket = wl_display_add_socket_auto(server.wl_display);
	if (!socket) {
		wlr_backend_destroy(server.backend);
		return 1;
	}

	/* Start the backend. This will enumerate outputs and inputs, become the DRM
	 * master, etc */
	if (!wlr_backend_start(server.backend)) {
		wlr_backend_destroy(server.backend);
		wl_display_destroy(server.wl_display);
		return 1;
	}

	/* Set the WAYLAND_DISPLAY environment variable to our socket and run the
	 * startup command if requested. */
	setenv("WAYLAND_DISPLAY", socket, true);
	if (startup_cmd) {
		if (fork() == 0) {
			execl("/bin/sh", "/bin/sh", "-c", startup_cmd, (void *)NULL);
		}
	}
	/* Run the Wayland event loop. This does not return until you exit the
	 * compositor. Starting the backend rigged up all of the necessary event
	 * loop configuration to listen to libinput events, DRM events, generate
	 * frame events at the refresh rate, and so on. */
	wlr_log(WLR_INFO, "Running Wayland compositor on WAYLAND_DISPLAY=%s",
			socket);
	wl_display_run(server.wl_display);


	/* Once wl_display_run returns, we destroy all clients then shut down the
	 * server. */
	wl_display_destroy_clients(server.wl_display);

	/* Every animation holds a toplevel pointer, and the clients that owned them
	 * are gone; nothing may tick again. */
	wl_event_source_remove(server.anim_timer);
	wl_event_source_remove(server.logout_timer);
	if (server.loading_timeout != NULL) {
		wl_event_source_remove(server.loading_timeout);
	}
	if (server.loading_anim != NULL) {
		wl_event_source_remove(server.loading_anim);
	}
	if (server.loading_star_buffer != NULL) {
		wlr_buffer_drop(server.loading_star_buffer);
	}
	if (server.loading_bar_track_buffer != NULL) {
		wlr_buffer_drop(server.loading_bar_track_buffer);
	}
	if (server.loading_bar_fill_buffer != NULL) {
		wlr_buffer_drop(server.loading_bar_fill_buffer);
	}

	wl_list_remove(&server.new_xdg_toplevel.link);
	wl_list_remove(&server.new_xdg_popup.link);
	/* wlroots asserts that nobody is still listening when it tears its managers
	 * down, so these two must go before wl_display_destroy — leaving them behind
	 * is an abort on every exit, not a clean shutdown. */
	wl_list_remove(&server.new_decoration.link);
	wl_list_remove(&server.new_layer_surface.link);

	wl_list_remove(&server.cursor_motion.link);
	wl_list_remove(&server.cursor_motion_absolute.link);
	wl_list_remove(&server.cursor_button.link);
	wl_list_remove(&server.cursor_axis.link);
	wl_list_remove(&server.cursor_frame.link);

	wl_list_remove(&server.new_input.link);
	wl_list_remove(&server.request_cursor.link);
	wl_list_remove(&server.pointer_focus_change.link);
	wl_list_remove(&server.request_set_selection.link);

	wl_list_remove(&server.new_output.link);

	wlr_scene_node_destroy(&server.scene->tree.node);
	wlr_xcursor_manager_destroy(server.cursor_mgr);
	wlr_cursor_destroy(server.cursor);
	wlr_allocator_destroy(server.allocator);
	wlr_renderer_destroy(server.renderer);
	wlr_backend_destroy(server.backend);
	wl_display_destroy(server.wl_display);
	return 0;
}
