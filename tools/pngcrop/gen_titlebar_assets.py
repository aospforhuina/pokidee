#!/usr/bin/env python3
"""M8 타이틀바 자산 생성 — 레퍼런스 buttons.png에서 버튼 픽셀을 그대로 추출.

프로그램으로 그라디언트를 근사하지 않고, 사용자가 제공한 레퍼런스 버튼
클로즈업(buttons.png)에서 원형 마스크를 씌워 버튼 3개를 그대로 C 헤더로
구운다. 이러면 계단·음영 문제가 없다(원본 픽셀이니).

버튼 좌표 (buttons.png 58x22 실측):
  닫기(빨강)  x 3..14,  y 6..17   중심 (8.5, 11.5)
  최소(노랑)  x 23..34, y 6..17   중심 (28.5,11.5)
  최대(초록)  x 43..54, y 6..17   중심 (48.5,11.5)
각 지름 12, 원 밖(타이틀바 배경 #404040)은 알파 0으로 떼어낸다.

호버 글리프(×/−/▢)는 레퍼런스(호버 전)에 없어, 여기서는 SVG 없이 점/선으로
그린다 (기존 방식 유지). 바는 중간톤 회색 단색.

표준 라이브러리만 쓴다.
"""
import math
import sys
import os

sys.path.insert(0, os.path.dirname(os.path.abspath(__file__)))
from crop import read_png  # noqa: E402

BTN = 12
BAR_H = 22
BAR_W = 64

# 레퍼런스 버튼 클로즈업 — 소스 크기/좌표
REF = "/home/ubuntu/refs/mojave/screenshots/new-ref-11-2/buttons.png"
BTN_BOX = {
    # name: (x0, y0, cx, cy)
    'close':    (3, 6, 8.5, 11.5),
    'minimize': (23, 6, 28.5, 11.5),
    'maximize': (43, 6, 48.5, 11.5),
}


def rgb(c):
    c = c.lstrip('#')
    return tuple(int(c[i:i + 2], 16) for i in (0, 2, 4))


def bgr(col):
    r, g, b = col
    return (b, g, r)


BAR_COLOR = rgb('#404040')   # 레퍼런스 타이틀바 배경 실측
GLYPH = bgr((70, 70, 70))


def extract_button(source, x0, y0, cx, cy):
    """buttons.png 픽셀을 원형 마스크로 잘라 12x12 raw RGBA(BGRA)로."""
    w, h, ch, data = source
    st = w * ch
    diam = BTN
    out = bytearray(diam * diam * 4)
    r = diam / 2
    for j in range(diam):
        for i in range(diam):
            sx, sy = x0 + i, y0 + j
            dist = math.hypot((sx + 0.5) - cx, (sy + 0.5) - cy)
            o = (j * diam + i) * 4
            if dist >= r:
                out[o + 3] = 0          # 원 밖 투명
                continue
            so = sy * st + sx * ch
            r_, g_, b_ = data[so], data[so + 1], data[so + 2]
            # BGRA 저장 (loading_pixel_buffer_create가 B,G,R,A로 읽는다)
            out[o] = b_
            out[o + 1] = g_
            out[o + 2] = r_
            out[o + 3] = 255
    return diam, diam, out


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
    c = 5   # 중심 (5.5,5.5) — 5,6 둘 다 대칭축
    def put(x, y):
        if 0 <= x < w and 0 <= y < h:
            o = (y * w + x) * 4
            px[o:o + 3] = bytes(GLYPH)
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
    source = read_png(REF)
    out = []
    out.append("/* 생성 파일 — 손으로 고치지 않는다.")
    out.append(" * tools/pngcrop/gen_titlebar_assets.py로 구웠다.")
    out.append(" * DRM_FORMAT_ARGB8888, 리틀엔디언 메모리 순서(B, G, R, A).")
    out.append(" * 버튼: refs/mojave/screenshots/new-ref-11-2/buttons.png에서 원형 추출.")
    out.append(" * 바: 단색 #404040. 호버 글리프는 점/선. */")
    out.append("")
    out.append("#ifndef TITLEBAR_ASSETS_H")
    out.append("#define TITLEBAR_ASSETS_H")
    out.append("")

    to_header('titlebar', *make_bar(), out)

    for cname in ('close', 'minimize', 'maximize'):
        x0, y0, cx, cy = BTN_BOX[cname]
        to_header(f'traffic_{cname}', *extract_button(source, x0, y0, cx, cy), out)

    for cname in ('close', 'minimize', 'maximize'):
        to_header(f'glyph_{cname}', BTN, BTN, draw_glyph(cname), out)

    out.append("#endif")
    print("\n".join(out))


if __name__ == "__main__":
    main()