# Perennis

나만의 Wayland 데스크톱 환경 — **wlroots 기반 컴포지터 + Qt6/QML 셸(100% 커스텀 드로잉)**.

- **지금 어디까지?** M1~M4 완료, M5 1차·2차 완료(세부 항목 남음), **M6 진행 중**
  (1~3단계 완료) → [마일스톤](#마일스톤)
- **써보려면** VM에서 `./run.sh` → [실행 방법](#실행-방법)
- **설계·구현 상세는** [plan.md](plan.md)

## 단축키

| 키 | 동작 |
|---|---|
| `Alt+Escape` | 컴포지터 종료 |
| `Alt+F2` | 다음 창으로 포커스 순환 (최소화된 창도 되살림) |
| `Alt+F9` | 지금 창 최소화 |
| `Alt+F10` | 지금 창 최대화 ↔ 원래 크기 |

`Alt+F1`은 쓰지 않는다 — VM을 Proxmox 콘솔로 몰기 때문에 키가 컴포지터에
도달하기 전에 호스트가 먹는다.

## 사용법

### 독 (Dock)

화면 아래 떠 있는 런처. 아이콘을 누르면 앱이 뜬다.

- **밑줄이 그어진 아이콘** = 그 앱의 창이 떠 있다는 뜻. 누르면 그 창이 앞으로
  나오고, 최소화돼 있었으면 되살아난다.
- 밑줄이 없으면 창이 없다는 뜻이라 새로 실행한다.
- 아이콘은 freedesktop 아이콘 테마에서 이름으로 찾는다. 테마에 없으면 앱 이름
  첫 글자를 그린다 (`fuzzel`은 아이콘이 없어 `L`).

기본 런처: Terminal(`foot`) · Launcher(`fuzzel`) · Editor(`kate`) · Firefox

### 창

- **트래픽 라이트 3버튼** — 타이틀바 왼쪽 위: 닫기 · 최소화 · 최대화
- **열고 닫을 때 슬라이드** — 창이 뜰 때 아래에서 살짝 올라오고, 최소화하면
  독 쪽으로 내려가 사라진다 (0.15초)
- **이동** — 타이틀바를 끌면 창이 움직인다
- **크기조절** — 창 가장자리 6px 안쪽을 끌면 크기가 바뀐다
- 최대화하면 상단바 아래 영역을 채우고 독과 8px 떨어진다

### 상단바

화면 맨 위 macOS 메뉴바 자리.

- 왼쪽은 사과 자리(메뉴)와 **앞에 있는 창의 실제 메뉴**(D-Bus `com.dbusmenu`),
  오른쪽은 상태 아이콘과 시계다. 앞에 메뉴를 내놓을 앱이 없으면 셸이 자기 메뉴
  (File·Window)를 대신 든다.
- 사과 자리에는 실제로 있는 것만 둔다 — About This Mac(정보 창) · Sleep · Restart… ·
  Shut Down… · Log Out…(창을 닫고 세션을 끝낸다).

## 마일스톤

| | 내용 | 상태 |
|---|---|---|
| M1 | 기본 컴포지터 — 창 표시·이동·리사이즈·키바인드·종료 | ✅ |
| M2 | layer-shell — 셸이 화면에 붙는 토대 | ✅ |
| M3 | Qt/QML 셸 — 상단바·Dock | ✅ |
| M4 | 창 장식(3버튼) | ✅ |
| | 최소화 / 최대화 | ✅ |
| | 창 목록 (Dock 밑줄 · 클릭 복원) | ✅ |
| | 애니메이션 (열기·최소화·복원·최대화 슬라이드) | ✅ |
| | HiDPI / fractional scaling | ✅ |
| | 멀티모니터 (커서가 있는 화면에 창을 띄움) | ✅ |
| | XWayland | 보류 — Firefox가 Wayland 네이티브라 필요 없음 |
| M5 | macOS풍 디자인 (셸 외형, 창 장식 외형, 애니메이션 곡선) | 🔶 1차·2차 완료 |
| M6 | **셸이 컴포지터를 제어한다** (세션 프로토콜 · 창 제어 · 상단바 앱 이름 자리) | 🔶 1~3단계 완료 |

**다음 순서:** M6 4~6단계(컴포지터가 창 제어 요청을 청취 → `WindowList` 확장 →
상단바 앱 이름 자리). M5에 남은 세부 항목은 그 뒤에.

## 실행 방법

VM의 tty1에서:

```sh
cd ~/perennis && ./run.sh
```

pull → 빌드 → 컴포지터 실행 → 로그 전송까지 한 번에 한다.
로그는 `/tmp/perennis-run.log`(컴포지터)와 `/tmp/dock.log`(셸)에 남는다.

## VM 준비 (최초 1회, VM에서 직접 실행)

1. 패키지 설치:
   ```
   sudo pacman -S --needed base-devel git wlroots0.20 wayland wayland-protocols \
       seatd foot mesa kate breeze-icons firefox
   ```
   `foot` = 테스트용 터미널, `kate`·`firefox` = Dock 런처가 띄우는 앱,
   `breeze-icons` = kate 아이콘 (없으면 Dock에 `K` 글자가 나온다)
2. seatd 활성화 + 권한:
   ```
   sudo systemctl enable --now seatd
   sudo usermod -aG seat $USER      # 재로그인 필요
   ```
3. 디스플레이 매니저 없이 **tty1에서 직접 실행**한다 (X/Wayland 없음 = 날것 TTY).

## 저장소 구조

```
perennis/
├── README.md          # 이 문서 — 사용자용
├── plan.md            # 설계·구현 상세
├── run.sh             # VM: pull + 빌드 + 실행 + 로그 전송
├── session.sh         # 컴포지터 안에서 띄울 것들 (셸)
├── push-logs.sh       # 실행 로그를 메인컴으로 전송
├── compositor/        # 컴포지터 — C + wlroots
├── shell/             # 셸 — Qt6/QML (Dock, 상단바)
└── tools/             # qmlrender — QML 조각을 개발 기계에서 그려 보는 도구
```

작업을 이어받을 때는 `HANDOVER.md`부터 읽는다 (`CURRENT_STATUS.md` → `NEXT_STEPS.md`
→ 필요할 때 `plan.md`).
