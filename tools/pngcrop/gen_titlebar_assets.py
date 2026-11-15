#!/usr/bin/env python3
"""M8 타이틀바 자산 생성 — 실측값으로 raw RGBA C 헤더를 구운다.

레퍼런스(terminal-titlebar.bmp, finder-window-titlebar.bmp)에서 픽셀 실측한
macOS Mojave 다크 타이틀바를, 로딩-스타(loading-star.h)처럼 raw RGBA C 헤더로
구워 컴포지터가 wlr_texture_from_pixels()로 띄운다.

표준 라이브러리만 쓴다. 호버 글리프(×/−/▢)는 폰트 없이 점/선으로 그린다
(버튼 지름 12px 안에 들어가는 작은 기호).
"""
import math
import struct

BTN = 12              # 버튼 지름 (실측)
BAR_H = 22            # 타이틀바 높이
BAR_W = 64            # 바 그라디언트 스프라이트 폭 (시작 단위)


def rgb(c):
    """'#rrggbb' → (r,g,b)"""
    c = c.lstrip('#')
    return tuple(int(c[i:i + 2], 16) for i in (0, 2, 4))


# ── 실측값 (M8, buttons.png — 레퍼런스 버튼 클로즈업) ──
# 버튼은 구면 그라디언트: 테두리=밝은 원색, 중심=어두운 색.
COLORS = {
    'close':    rgb('#fc4e50'),
    'minimize': rgb('#fec532'),
    'maximize': rgb('#38d544'),
}
CENTER = {
    'close':    rgb('#a8000f'),
    'minimize': rgb('#985602'),
    'maximize': rgb('#0c6801'),
}
# 바: 중간톤 회색 단색 (그라디언트 제거)
BAR_COLOR = rgb('#3f3f3f')
# C 쪽 loading_pixel_buffer_create는 DRM_FORMAT_ARGB8888 리틀엔디언(B,G,R,A)로
# 읽는다. 저장은 RGB지만 쓰기는 BGRA 순서로 해야 화면에 RGB가 맞게 나온다.
def bgr(col):
    """(r,g,b) → (b,g,r) — BGRA 메모리 순서로 저장하기 위함."""
    r, g, b = col
    return (b, g, r)


# 글리프 색 — 밝은 트래픽 라이트 위 검정 기호가 "진하다"고 해, 완전 검정보다
# 덜 진한 짙은 회색으로 (대비는 유지). BGRA 저장.
GLYPH = bgr((70, 70, 70))


def make_button(cname, diam=BTN):
    """매끄러운 구면 그라디언트 원 버튼 (레퍼런스 실측: 테두리 밝음→중심 어두움).

    12x12라 방사형 색을 연속적으로 계산해 거침(계단)을 줄인다. normalize된
    원상대거리 d∈[0,1]에 대해 밝기 = 1 - d^1.6 대신 d-코사인 곡선으로
    부드럽게. 원 밖은 알파 0."""
    edge = COLORS[cname]       # 테두리 (밝은 원색)
    center = CENTER[cname]     # 중심 (어두운 색)
    w = h = diam
    px = bytearray(w * h * 4)
    cx = cy = (diam - 1) / 2
    r = diam / 2
    for y in range(h):
        for x in range(w):
            dist = math.hypot(x - cx, y - cy)
            if dist >= r:
                continue  # 원 밖(알파 0)
            t = dist / r                      # 0(중심)..1(가장자리)
            # 코사인 가감: 중심부는 어둡게, 가장자리는 밝게, 중간은 매끄럽게.
            k = (1 - math.cos(t * math.pi)) / 2   # 0(중심)→1(가장자리) 부드럽다
            col = tuple(int(edge[i] * k + center[i] * (1 - k)) for i in range(3))
            o = (y * w + x) * 4
            px[o:o + 3] = bytes(bgr(col))
            px[o + 3] = 255
    return w, h, px


def make_bar(h=BAR_H, w=BAR_W):
    """단색 바 (그라디언트 제거). 중간톤 회색."""
    px = bytearray(w * h * 4)
    col = BAR_COLOR
    for y in range(h):
        for x in range(w):
            o = (y * w + x) * 4
            px[o:o + 3] = bytes(bgr(col))
            px[o + 3] = 255
    return w, h, px


def draw_glyph(cname, w=BTN, h=BTN):
    """버튼 크기 스프라이트에 글리프(×/−/▢)를 버튼 원 중심에 정확히 대칭으로
    그린다. 지름 12(원 중심 5.5,5.5)라 짝수 폭 — 중심을 (5,5)·(6,6) 둘 다
    대칭 축으로 삼아 1px 치우침이 없게 한다."""
    px = bytearray(w * h * 4)
    def put(x, y):
        if 0 <= x < w and 0 <= y < h:
            o = (y * w + x) * 4
            px[o:o + 3] = bytes(GLYPH)
            px[o + 3] = 255
    # 중심 좌표 5.5 기준 — 5와 6이 모두 중심. 대칭으로만 그린다.
    c = 5
    if cname == 'close':
        # × — 두 대각선(＼,／). 중심 (5.5,5.5) 기준, 각 1px 두께.
        # 실제 macOS 닫기 아이콘은 가느다란 × 이다.
        for i in range(-2, 3):
            put(c + i, c + i)      # ＼ ↘
            put(c - i, c - i)      # ＼ ↖
            put(c + i, c - i)      # ／ ↙
            put(c - i, c + i)      # ／ ↗
    elif cname == 'minimize':
        # − — 가로 막대, 중심 y=5.5(x: 5,6). 폭 6, 대칭.
        for x in range(3, 9):
            put(x, 5)
            put(x, 6)
    elif cname == 'maximize':
        # ▢ — 정사각형 테두리, 중심 (5.5,5.5). 4x4 박스(x 4..7), 좌우·상하 대칭.
        for x in range(4, 8):
            put(x, 4)
            put(x, 7)
        for y in range(4, 8):
            put(4, y)
            put(7, y)
    return px


# ── C 헤더 출력 ──
def to_header(name, w, h, px, out):
    out.append(f"static const unsigned char {name}_PIXELS[] = {{")
    n = 0
    row = []
    for b in px:
        row.append(f"{b:3d}")
        n += 1
        if n % 16 == 0:
            out.append("    " + ", ".join(row) + ",")
            row = []
    if row:
        out.append("    " + ", ".join(row) + ",")
    out.append("};")
    out.append(f"#define {name}_WIDTH {w}")
    out.append(f"#define {name}_HEIGHT {h}")
    out.append("")


def main():
    out = []
    out.append("/* 생성 파일 — 손으로 고치지 않는다.")
    out.append(" * tools/pngcrop/gen_titlebar_assets.py로 구웠다.")
    out.append(" * DRM_FORMAT_ARGB8888, 리틀엔디언 메모리 순서(B, G, R, A).")
    out.append(" * 실측: refs/mojave/screenshots/terminal|finder-window-titlebar.bmp */")
    out.append("")
    out.append("#ifndef TITLEBAR_ASSETS_H")
    out.append("#define TITLEBAR_ASSETS_H")
    out.append("")

    # 바
    for name, (w, h, px) in [('bar', make_bar())]:
        to_header('titlebar', w, h, px, out)

    # 버튼 3개 (구면)
    for cname in ('close', 'minimize', 'maximize'):
        w, h, px = make_button(cname)
        to_header(f'traffic_{cname}', w, h, px, out)

    # 호버 글리프 3개
    for cname in ('close', 'minimize', 'maximize'):
        px = draw_glyph(cname)
        to_header(f'glyph_{cname}', BTN, BTN, px, out)

    out.append("#endif")
    print("\n".join(out))


if __name__ == "__main__":
    main()