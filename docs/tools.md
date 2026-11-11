# 픽셀 실측 도구 (Mojave 레퍼런스 → 값 추출)

이전 세션 에이전트들이 임시로 만들어 쓴, **표준 라이브러리만 쓰는** 픽셀/이미지
도구 모음. 외부 의존성(PIL/numpy)이 없어 어떤 환경이든 돌아간다. 레퍼런스
스크린샷을 **눈으로 보지 않고** 특정 좌표의 색·경계를 수치로 뽑는 데 쓴다.

> ⚠ **도구 위치:** 저장소가 아니라 `~/.claude/scratchpad/pngcrop/`. 임시 성격이라
> 커밋하지 않는다. 새 세션에서도 같은 위치를 쓴다(스냅샷이 아닌 실측값만 저장소에).
> 이 문서는 도구의 존재와 사용법을 기억하기 위한 색인이다.

## 파일 구성

| 파일 | 역할 |
|---|---|
| `crop.py` | PNG 디코드/재인코드 + 자르기/확대 + 좌표 색 샘플. **기반 인프라** (`read_png`·`write_png` 제공) |
| `analyze.py` | 색 경계 스캔 — 버튼·바 경계, 크기, 색 전이 지점을 쫓는다 |
| `bmp2png.py` | BMP→PNG. **헤더의 bfOffBits가 14로 잘못 적혀 있어도** 파일 끝에서 읽어 올바르게 변환 |
| `dock_measure.py` | 색 구분(중성 어두움/채도 있음)으로 독 영역·간격을 자동 측정. 실측 스크립트의 **패턴 예시** |

## 사용법

### 0) 공통 전제
모든 도구는 CWD에 다른 파일이 없어도 path 삽입으로 자기 디렉터리를 참조한다.
`read_png`/`write_png`를 import하는 파일들은 `sys.path.insert(0, "<dir>")`로
`crop.py`를 찾는다.

### 1) BMP → PNG (레퍼런스가 .bmp면 먼저)
```sh
python3 bmp2png.py ref.bmp ref.png
# 부팅: ref.png  WxH bpp=32 ...   (알파 포함 RGBA PNG로 저장)
```
`bmp2png.py`는 `comp==3`(BI_BITFIELDS)면 마스크로 채널 순서를, 아니면 BGR(A)
기본값을 쓴다. top-down(h<0)이면 뒤집어 저장한다.

### 2) 좌표 색 샘플 (특정 지점의 정확한 hex)
```sh
python3 crop.py --sample ref.png 10,5 20,12  # 각 좌표의 #rrggbb (+rgba)
```
```txt
(  10,  5) #222325  rgba(34,35,37,255)
```
버튼 한 점, 바 한 점의 정확한 색을 잡을 때 쓴다.

### 3) 색 경계 스캔 (크기·경계 추출) — 실측의 핵심
```sh
python3 analyze.py ref.png col <x> [y0 y1]   # 세로 스캔: 색 바뀌는 모든 y 출력
python3 analyze.py ref.png row <y> [x0 x1]   # 가로 스캔: 색 바뀌는 모든 x 출력
python3 analyze.py ref.png box               # 크기만 출력
```
```txt
col=40 y=  8  #222325        ← 버튼 원 시작(y)
col=40 y= 20  #ffffff a=255   ← 글리프/강조 지점
```
스캔은 `fixed` 좌표 하나를 정하고 그 축으로 쭉 읽으며 **색이 달라지는 지점만**
찍는다. 바 높이·버튼 지름·버튼 간격·글리프 위치를 이걸로 재면 된다.

### 4) 자르기/확대 (특정 영역만)
```sh
python3 crop.py in.png out.png <x> <y> <w> <h> [scale]  # scale=정수 배율
```

### 5) 전용 실측 스크립트 (독 처럼)
`dock_measure.py`처럼 대상에 맞춰 색 술어로 영역을 찾는 스크립트를 만들어 쓴다.
(예: 중성 어두운 픽셀의 행/열 분포 → 독 세로/가로/아이콘/배경색)

## 팁 — 타이틀바 실측 순서 (M8, 새 레퍼런스 기준)
1. 사용자가 새로 찍은 macOS 창 스크린샷(다크)을 `refs/`에 추가
2. `bmp2png.py`로 그 파일을 PNG로 변환 (bmp면)
3. `crop.py --sample`으로 버튼 중앙/가장자리, 바 배경 몇 점 색
4. `analyze.py col/row`로 버튼 원 지름·간격·바 높이 경계
5. 글리프(×/−/▢)는 버튼 안의 밝은 픽셀 분포로 윤곽 확인

## 더 없음 (전수 조사 완료)

`~/.claude/scratchpad/pngcrop/`가 이전 실측 도구의 **전부**다. 그 외에
픽셀/이미지 실측 파이썬을 저장소·홈·/tmp 어디에도 두지 않았다 (플러그인·다른
프로젝트 코드는 무관).

> ⚠ **레퍼런스는 새로 찍은 것을 쓴다.** M8 타이틀바 실측은 사용자가 새로 찍는
> macOS 창 스크린샷(다크, HiDPI 끔)을 기준으로 한다. 과거에 남아 있던
> `/tmp/*.png`·`refs/mojave/*.bmp`(macosdock 등)는 정확성·요청사항 일치가
> 보장되지 않아 **실측 재료로 쓰지 않는다.** 새 사진이 오면 `bmp2png.py`로
> PNG로 바꿔 `crop.py --sample`·`analyze.py`로 실측한다.
>
> 지금 저장소에 있는 레퍼런스 BMP 파일명:
> `refs/mojave/screenshots/finder-window-titlebar.bmp`,
> `refs/mojave/screenshots/terminal-titlebar.bmp` — 실측 전에 새 사진으로 갈아끼운다.

## 관련: 픽셀→C 헤더 구우기 (`loading-star.h`)
M7 부팅 로딩 ✦는 QML을 렌더한 뒤 `/tmp/png2header.py`로 raw RGBA C 헤더로 구워
`wlr_texture_from_pixels()`로 띄웠다. 결과물: `compositor/src/loading-star.h`
(`#define …_WIDTH/_HEIGHT`, `static const unsigned char …_PIXELS[]`, B,G,R,A
리틀엔디언). 같은 방식으로 타이틀바 글리프/바 그라디언트도 C 헤더로 구울 수 있다.
(스크립트는 /tmp에 있어 임시 — 필요하면 재작성)