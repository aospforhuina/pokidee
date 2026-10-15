# Pokidee

나만의 Wayland 데스크톱 환경 — **wlroots 기반 컴포지터 + Qt6/QML 셸(100% 커스텀 드로잉)**.

> **현재 상태 (2026-10-15)**
> M1(기본 컴포지터) · M2(layer-shell) · M3(Dock·상단바) 완료. M4 진행 중 —
> 창 장식·최소화/최대화·창 목록(Dock 밑줄)까지 끝났고, 애니메이션·멀티모니터·
> HiDPI가 남았다. XWayland는 보류 (파이어폭스가 Wayland 네이티브).
> 아래는 최초 계획서 원문이며, 실제 진행 상황은 이 문서 하단 로드맵과 다를 수 있다.

## 키바인드

| 키 | 동작 |
|---|---|
| `Alt+Escape` | 컴포지터 종료 |
| `Alt+F2` | 다음 창으로 포커스 순환 (최소화된 창도 되살린다) |
| `Alt+F9` | 포커스된 창 최소화 |
| `Alt+F10` | 포커스된 창 최대화 토글 (상단바 아래 영역을 채움) |

Dock에서 창이 있는 앱은 아이콘 밑에 밑줄이 그어진다. 그 아이콘을 누르면 창이 앞으로
나오고, 최소화돼 있었으면 되살아난다. 창이 하나도 없는 앱은 대신 실행된다.

아이콘은 freedesktop 아이콘 테마에서 이름으로 찾는다 (`foot`, `firefox`처럼 앱이 직접
설치한 아이콘은 hicolor에서 찾아진다). 테마에 없는 이름은 앱 이름 첫 글자로 그려진다 —
그래서 `fuzzel`은 아이콘이 없어 `L`, `kate`는 `breeze-icons`가 없으면 `K`로 나온다.

`Alt+F1`은 쓰지 않는다 — 테스트 VM을 Proxmox 콘솔로 몰기 때문에 키가 VM에
도달하기 전에 호스트가 먹는다.

---

# Pokidee — 나만의 Wayland 컴포지터: 1차 계획

## Context (왜 이걸 하는가)

사용자는 KDE 디자인에 만족하지 못해, **자신만의 UI/UX를 제공하는 Wayland
데스크톱 환경**을 만들려 한다. 컴포지터를 백지에서 짜는 건 비현실적이라
**wlroots**를 기반으로 한다.

전략: **동작하는 최소 컴포지터를 먼저 만들고, 그 위에 디자인을 나중에 씌운다.**
macOS풍 디자인은 지금 단계가 아니다 — **1차는 순수 최소 컴포지터만** 다룬다.

디자인 종속성 배제 원칙: 어떤 툴킷도 UI 외형을 강제하면 안 된다. 따라서 셸은
(훨씬 뒤 마일스톤에서) **Qt/QML 100% 커스텀 드로잉**(스톡 위젯 0개, Qt는 폰트·GL·
애니메이션 엔진으로만)으로 만든다.

## 확정된 결정 (사용자 승인)

| 항목 | 결정 |
|------|------|
| 컴포지터 코어 | **C**, wlroots 기반, tinywl 0.20.2 포크 |
| UI 셸 | 별도 Wayland 클라이언트 + layer-shell, Qt6/QML 100% 커스텀 |
| 1차 범위 | **기본 컴포지터만** — 앱 표시, 창 이동/리사이즈(floating), 키바인드, 종료 |
| 개발 위치 | 메인컴 = 코드 작성·git / **테스트 위치 = Proxmox Arch VM의 날것 TTY** |
| 코드 동기화 | **git** (VM이 메인 repo를 remote로 pull) |
| seat 관리 | **seatd 데몬** (VM) |
| 렌더러 | GL/소프트웨어 **둘 다 대비** (VM 그래픽 구성 미확정) |

## 검증된 환경 사실 (실측)

- 메인컴: Arch, gcc 16.2.1, meson/ninja/git, **wlroots0.20 0.20.2 설치됨**
- pkg-config 이름은 **`wlroots-0.20`** (`wlroots` 아님). tinywl 0.20.2 Makefile이
  이미 이 이름을 쓰므로 **수정 불필요** ✓
- wayland-server 1.26.0, wayland-protocols 1.49, `wayland-scanner` ✓
- **소스 정본: `https://gitlab.freedesktop.org/wlroots/wlroots.git` (tag `0.20.2`)**
  ⚠️ GitHub `swaywm/wlroots`는 **2022년 archived** — 쓰면 안 됨 (낡은 API)
- tinywl 0.20.2 = 단일 `tinywl.c` 1101줄 + Makefile + LICENSE(MIT)
- 셸용 Qt6(`qt6-declarative`,`qt6-shadertools`,`layer-shell-qt`)은 메인컴에 이미 있음

## 개발 → 테스트 흐름

```
메인컴(Arch)                 Proxmox Arch VM (날것 TTY)
────────────                 ──────────────────────────
코드 편집                    build deps + wlroots0.20 + seatd 설치 (1회)
git commit                   git pull  ← 메인 repo를 SSH remote로
                             make
                             tty1에서 ./pokidee -s foot  (DRM backend)
```
- 소스의 정본은 메인 repo. VM은 pull만 한다.
- VM이 메인에 SSH 접속 가능해야 함(`ssh://arch@<메인IP>/home/arch/Projects/pokidee`).

## 디렉토리 구조

```
pokidee/
├── CLAUDE.md
├── README.md
├── run.sh                 # VM: pull + 빌드 + 실행 + 로그 전송
├── session.sh             # 컴포지터 안에서 띄울 것들 (Dock, 터미널)
├── push-logs.sh           # 실행 로그를 메인컴으로 전송
├── compositor/
│   ├── Makefile
│   ├── LICENSE            # MIT (tinywl)
│   ├── protocol/          # vendored wlr-layer-shell XML
│   └── src/pokidee.c      # tinywl.c 포크
└── shell/
    ├── Makefile
    ├── main.cpp           # 앱 실행(QProcess)만 담당하는 최소 진입점
    └── main.qml           # Dock — 100% 커스텀 드로잉
```

## VM 준비 (1회성, 사용자가 VM에서 실행)

1. 빌드/실행 의존성 설치:
   `sudo pacman -S --needed base-devel git wlroots0.20 wayland wayland-protocols seatd foot mesa kate breeze-icons firefox`
   (`foot` = Wayland 네이티브 경량 터미널 — VM 테스트용. `kate`·`firefox` = Dock 런처가
   띄우는 앱. `breeze-icons` = kate의 아이콘 — 없으면 Dock에 `K` 글자가 나온다)
2. seat: `sudo systemctl enable --now seatd` + `sudo usermod -aG seat $USER`
   → 재로그인 필요. 필요 시 `video` 그룹도 추가.
3. 디스플레이 매니저 없이 **tty1에서 직접 실행** (X/Wayland 없음 = 날것 TTY).

## 1차 마일스톤: 기본 컴포지터

### 1. tinywl 0.20.2 포크 → `compositor/`
- freedesktop GitLab tag `0.20.2`에서 `tinywl/{tinywl.c,Makefile,LICENSE}` 확보:
  ```bash
  git clone --depth 1 --branch 0.20.2 --filter=blob:none --sparse \
    https://gitlab.freedesktop.org/wlroots/wlroots.git /tmp/wlr-src
  # /tmp/wlr-src/tinywl/ 내용을 compositor/ 로 복사
  ```
- `tinywl.c` → `src/pokidee.c`, Makefile 타깃/파일명 `pokidee`로 변경.
- **검증:** `cd compositor && make` → `-Werror` 통과, `pokidee` 생성.

### 2. VM git 동기화
- 메인: `git init`, `.gitignore`(`pokidee`,`*.o`), 커밋.
- VM: `git clone ssh://arch@<메인IP>/home/arch/Projects/pokidee`
- **검증:** VM에서 `cd pokidee/compositor && make` 성공.

### 3. VM TTY에서 첫 구동 (DRM backend)
- tty1 로그인 후:
  ```bash
  ./pokidee -s foot
  # GL이 안 뜨면 소프트웨어로: WLR_RENDERER=pixman ./pokidee -s foot
  # 그래도 실패 시: WLR_RENDERER_ALLOW_SOFTWARE=1 추가
  ```
- **검증:** VM 콘솔(Proxmox noVNC/SPICE)에 컴포지터가 뜨고 그 안에 `foot` 창이 보임.

### 4. 기본 동작 확인 (tinywl 내장)
- 마우스로 창 **이동/리사이즈**(가장자리), `Alt+F1` 창 순환, `Alt+Escape` 종료

### 5. 터미널 스폰 키바인드
- tinywl은 커스텀 키바인드가 없어 `-s`로만 앱을 띄운다. 반복 테스트가 불편하면
  `keyboard_handle_key`에 **~10줄**로 "터미널 스폰(`foot`)" 하나만 추가.

## 리스크 & 대응

- **VM에 GL 가속이 없을 수 있음** (Proxmox 콘솔은 보통 3D 미지원):
  기본 렌더 실패 시 소프트웨어 렌더러로 폴백. 로직 검증엔 충분.
  - 컴포지터: pixman 렌더러
  - Qt 셸: `QT_QUICK_BACKEND=software`
- **seat/권한**: seatd 활성화 + `seat` 그룹 미적용 시 "failed to open DRM device"
  등이 뜬다 → 그룹 적용 후 재로그인으로 해결.
- **실기 배포(메인컴 하드웨어)는 이번 범위 밖.** 나중에 다룬다.

## 로드맵

- **M1**: 기본 컴포지터 — 앱 표시, 창 이동/리사이즈, 키바인드, 종료 ✅
- **M2**: layer-shell(`wlr_layer_shell_v1`) 등록 ✅
- **M3**: Qt6/QML 셸(상단바·Dock), 100% 커스텀 컴포넌트
  - Dock ✅ (호버·클릭 실행, 테마 아이콘, 창 있는 앱은 밑줄 — 눌러서 복원)
  - 상단바 ✅ (메뉴·시계, exclusive_zone으로 창이 안 가림)
- **M4**: XWayland, HiDPI/fractional scaling, 멀티모니터, 창 장식, 애니메이션
  - 창 장식 ✅ (xdg-decoration SSD — 타이틀바 + 트래픽 라이트 3버튼)
  - 최소화/최대화 ✅ (`Alt+F9` / `Alt+F10`, Dock 밑줄 클릭으로도 복원)
  - 창 목록 ✅ (`zwlr_foreign_toplevel_management_v1` — 셸이 직접 바인딩)
  - 애니메이션 ⬜ / 멀티모니터 ⬜ / HiDPI·fractional ⬜
  - XWayland ⬜ (Firefox가 Wayland 네이티브라 보류)
- **M5**: macOS풍 디자인 적용
