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

WIDTH = 32            # 버튼/바 스프라이트 공통 폭 (바는 가로로 타일)
BTN = 12              # 버튼 지름 (실측)
BAR_H = 22            # 타이틀바 높이
BAR_W = 64            # 바 그라디언트 스프라이트 폭 (시작 단위)


def lerp(a, b, t):
    return tuple(int(a[i] + (b[i] - a[i]) * t) for i in range(3))


def clamp(v, lo=0, hi=255):
    return max(lo, min(hi, int(v)))


def rgb(c):
    """'#rrggbb' → (r,g,b)"""
    c = c.lstrip('#')
    return tuple(int(c[i:i + 2], 16) for i in (0, 2, 4))


# ── 실측값 ──
# 버튼: 테두리 밝음 → 중심 어두움 구면 그라디언트
COLORS = {
    'close':    (rgb('#fc4e50'), rgb('#a8000f')),
    'minimize': (rgb('#fec532'), rgb('#985602')),
    'maximize': (rgb('#38d544'), rgb('#0c6801')),
}
# 바: 상단선(라운드) → 상단 본체 → 하단
BAR_GRAD = [rgb('#595959'), rgb('#414141'), rgb('#3c3c3c')]
# C 쪽 loading_pixel_buffer_create는 DRM_FORMAT_ARGB8888 리틀엔디언(B,G,R,A)로
# 읽는다. 저장은 RGB지만 쓰기는 BGRA 순서로 해야 화면에 RGB가 맞게 나온다.
def bgr(col):
    """(r,g,b) → (b,g,r) — BGRA 메모리 순서로 저장하기 위함."""
    r, g, b = col
    return (b, g, r)


# 글리프 색 — macOS는 밝은 트래픽 라이트 위에 진한(어두운) 기호를 쓴다.
GLYPH = bgr((0, 0, 0))  # 검정 글리프


def make_button(cname, diam=BTN):
    """지름 diam의 구면 그라디언트 버튼 → (w,h,rgba)"""
    edge, center = COLORS[cname]
    w = h = diam
    px = bytearray(w * h * 4)
    cx = cy = (diam - 1) / 2
    r = diam / 2
    for y in range(h):
        for x in range(w):
            dist = math.hypot(x - cx, y - cy)
            if dist > r:
                continue  # 원 밖
            # 구면: 중심(떨어진 0)은 어둡게, 가장자리는 밝게
            # dist/r: 0(중심)..1(가장자리)
            edge_amt = (dist / r) ** 1.6
            # 가장자리도 반사로 약간 밝게, 구면 중앙 약간 하이라이트
            col = lerp(center, edge, edge_amt)
            o = (y * w + x) * 4
            px[o:o + 3] = bytes(bgr(col))
            px[o + 3] = 255
    return w, h, px


def make_bar(h=BAR_H, w=BAR_W):
    """세로 그라디언트 바. 위(상단선)→본체 상단→하단"""
    px = bytearray(w * h * 4)
    for y in range(h):
        # y=0: 상단선(가장 밝음), 짧게; 1..h-1 본체
        if y < 1:
            t = 0.0
        else:
            t = min(1.0, (y - 1) / max(1, (h - 2)))
            if t < 0.35:
                t = 0.5 * (t / 0.35)  # 상단 #414141 부근
            else:
                t = 0.5 + 0.5 * ((t - 0.35) / 0.65)
        top = BAR_GRAD[0]
        mid = BAR_GRAD[1]
        bot = BAR_GRAD[2]
        if y < 1:
            col = top
        elif t <= 0.5:
            col = lerp(mid, top, t * 2)  # #414141→#595959 상단부
        else:
            col = lerp(mid, bot, (t - 0.5) * 2)  # #414141→#3c3c3c 하단부
        for x in range(w):
            o = (y * w + x) * 4
            px[o:o + 3] = bytes(bgr(col))
            px[o + 3] = 255
    return w, h, px


def draw_glyph(cname, w=BTN, h=BTN):
    """버튼 크기 스프라이트에 글리프(×/−/▢)를 흰색으로 그린다."""
    px = bytearray(w * h * 4)
    cx = w // 2
    cy = h // 2
    def put(x, y):
        if 0 <= x < w and 0 <= y < h:
            o = (y * w + x) * 4
            px[o:o + 3] = bytes(GLYPH)
            px[o + 3] = 255
    if cname == 'close':
        # × — 대각선 십자, 2px 두께
        for i in range(-3, 4):
            put(cx + i, cy + i)
            put(cx + i, cy - i)
            put(cx + i + 1, cy + i)
            put(cx + i + 1, cy - i)
    elif cname == 'minimize':
        # − — 가로 막대, y=cy, 2px
        for x in range(cx - 4, cx + 5):
            put(x, cy)
            put(x, cy + 1)
    elif cname == 'maximize':
        # ▢ — 정사각형 테두리 (다이아몬드는 macOS 기본이지만 레퍼런스는 ▢)
        for x in range(cx - 3, cx + 4):
            put(x, cy - 3)
            put(x, cy + 3)
        for y in range(cy - 2, cy + 3):
            put(cx - 3, y)
            put(cx + 3, y)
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