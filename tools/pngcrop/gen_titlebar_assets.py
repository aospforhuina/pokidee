#!/usr/bin/env python3
"""M8 타이틀바 자산 생성 — macOS 신호등 버튼을 SVG 실측값으로 렌더.

WhiteSur-gtk-theme의 titlebutton SVGs(src/assets/metacity-1/titlebuttons-Light)
에서 실측한 macOS 신호등 원형: 각 버튼은 2겹 원(바깥 어두운 원 + 안쪽 밝은
원)으로 구면을 이룬다. 색·반지름 비율을 그 SVG에서 가져와 12px로
안티앨리어싱(서브픽셀 커버리지)해서 계단 없이 그린다.

호버 글리프(×/−/▢)도 같은 SVG의 hover 파트를 참고하되, 여기서는 작은 점/선
으로 단순 대칭 렌더한다(12px에선 곡선 세부가 안 보이므로).

표준 라이브러리만 쓴다. 출력: compositor/src/titlebar-assets.h
"""
import math
import os
import sys

sys.path.insert(0, os.path.dirname(os.path.abspath(__file__)))

BTN = 12
BAR_H = 22
BAR_W = 64

# SVG 실측 (titlebuttons-Light) — (겉바닥 어두운 색, 안쪽 밝은 색)
# SVG: close #cb4e43/#fe6254, min #caa124/#fdc92d, max #20a932/#28d33f
# 바깥 원 반지름 3.866, 안쪽 원 반지름 3.590 (16px 아트보드)
# 우리 12px 버튼: 반지름 6, 안쪽은 같은 비율 (6 * 3.59/3.866 ≈ 5.57)
BUTTONS = {
    'close':    ('#cb4e43', '#fe6254'),
    'minimize': ('#caa124', '#fdc92d'),
    'maximize': ('#20a932', '#28d33f'),
}
OUTER_R = BTN / 2          # 6
# 안쪽(밝은) 원 반지름. macOS 신호등은 테두리(어두운)가 뚜렷히 보이므로
# SVG 비율(0.93)보다 좀 더 안쪽으로 — 12px 버튼에서 ~4.5가 자연스럽다.
INNER_R = 4.5

BAR_COLOR = (0x40, 0x40, 0x40)   # 단색 회색
GLYPH = (70, 70, 70)             # 호버 글리프 색 (BGRA로 저장)


def rgb(c):
    c = c.lstrip('#')
    return tuple(int(c[i:i + 2], 16) for i in (0, 2, 4))


def bgr(col):
    r, g, b = col
    return (b, g, r)


def make_button(cname, diam=BTN):
    """2겹 원(바깥 어두움 + 안쪽 밝음) macOS 신호등. 안티앨리어싱."""
    outer, inner = (rgb(x) for x in BUTTONS[cname])
    w = h = diam
    px = bytearray(w * h * 4)
    cx = cy = (diam - 1) / 2   # 5.5
    for y in range(h):
        for x in range(w):
            dist = math.hypot(x + 0.5 - cx, y + 0.5 - cy)
            if dist >= OUTER_R:
                continue  # 원 밖, 알파 0
            # 색: 안쪽 원이면 밝은 색, 그 밖(테두리)은 어두운 색
            col = inner if dist <= INNER_R else outer
            # 알파: 바깥 원 경계만 안티앨리어싱(안쪽은 아예 불투명)
            alpha = 255
            if dist > OUTER_R - 1.0:
                alpha = int(255 * max(0.0, min(1.0, OUTER_R - dist)))
            o = (y * w + x) * 4
            px[o:o + 3] = bytes(bgr(col))
            px[o + 3] = alpha
    return w, h, px


def make_bar(h=BAR_H, w=BAR_W):
    px = bytearray(w * h * 4)
    for y in range(h):
        for x in range(w):
            o = (y * w + x) * 4
            px[o:o + 3] = bytes(bgr(BAR_COLOR))
            px[o + 3] = 255
    return w, h, px


def draw_glyph(cname, w=BTN, h=BTN):
    px = bytearray(w * h * 4)
    c = 5   # 중심 (5.5,5.5) — 5,6 대칭축
    def put(x, y):
        if 0 <= x < w and 0 <= y < h:
            o = (y * w + x) * 4
            px[o:o + 3] = bytes(bgr(GLYPH))
            px[o + 3] = 255
    if cname == 'close':
        for i in range(-2, 3):
            put(c + i, c + i)
            put(c - i, c - i)
            put(c + i, c - i)
            put(c - i, c + i)
    elif cname == 'minimize':
        for x in range(3, 9):
            put(x, 5)
            put(x, 6)
    elif cname == 'maximize':
        for x in range(4, 8):
            put(x, 4)
            put(x, 7)
        for y in range(4, 8):
            put(4, y)
            put(7, y)
    return px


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
    out.append(" * 버튼: WhiteSur titlebutton SVG 실측(2겹 원). 바: #404040 단색. */")
    out.append("")
    out.append("#ifndef TITLEBAR_ASSETS_H")
    out.append("#define TITLEBAR_ASSETS_H")
    out.append("")

    to_header('titlebar', *make_bar(), out)

    for cname in ('close', 'minimize', 'maximize'):
        to_header(f'traffic_{cname}', *make_button(cname), out)

    for cname in ('close', 'minimize', 'maximize'):
        to_header(f'glyph_{cname}', BTN, BTN, draw_glyph(cname), out)

    out.append("#endif")
    print("\n".join(out))


if __name__ == "__main__":
    main()