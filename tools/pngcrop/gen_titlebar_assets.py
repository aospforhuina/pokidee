#!/usr/bin/env python3
"""M8 타이틀바 자산 생성 — 레퍼런스 traffic light buttons.png의 원을 잘라 12px로.

사용자 요청: 버튼은 '그리지 말고 이미지를 원형으로 잘라 삽입'한다.
레퍼런스(new-ref-11-2/traffic light buttons.png)의 위 밴드(호버 안 된 기본
버튼) 원 3개를 원형 크롭해 12x12로 영역-평균 축소한다. 원 밖은 알파 0.
배경이 투명이라 사각형이 안 보인다.

호버 글리프(×/−/▢)는 레퍼런스(호버 전)에 없어 작은 점/선으로 렌더.
바는 단색 회색.

표준 라이브러리만 쓴다.
"""
import os
import sys

sys.path.insert(0, os.path.dirname(os.path.abspath(__file__)))
from crop import read_png  # noqa: E402

BTN = 12
BAR_H = 22
BAR_W = 64

# 레퍼런스 큰 원 (중심, 반지름) — 위밴드 기본 버튼 실측
REF = "/home/ubuntu/refs/mojave/screenshots/new-ref-11-2/traffic light buttons.png"
CIRCLES = {
    'close':    (116.0, 116.0, 114.0),
    'minimize': (402.0, 116.0, 114.0),
    'maximize': (684.0, 116.0, 114.0),
}

BAR_COLOR = (0x40, 0x40, 0x40)
GLYPH = (70, 70, 70)


def bgr(col):
    r, g, b = col
    return (b, g, r)


def sample_circle(source, cx, cy, r, diam=BTN):
    """큰 원을 diam x diam 으로 영역-평균 축소. 원 밖 알파 0."""
    w, h, ch, data = source
    st = w * ch
    out = bytearray(diam * diam * 4)
    # 각 목표 픽셀에 대응하는 소스 원 영역의 사각형을 평균
    scale = (2 * r) / diam   # 소스 원 지름 / 목표 픽셀
    R2 = r * r
    for j in range(diam):
        for i in range(diam):
            # 목표 픽셀 중심의 소스 좌표
            sx = cx - r + (i + 0.5) * scale
            sy = cy - r + (j + 0.5) * scale
            o = (j * diam + i) * 4
            # 목표 픽셀의 소스 영역 (scale x scale)
            x0 = int(sx - scale / 2); x1 = int(sx + scale / 2)
            y0 = int(sy - scale / 2); y1 = int(sy + scale / 2)
            acc = [0, 0, 0, 0]; n = 0
            for yy in range(y0, y1 + 1):
                for xx in range(x0, x1 + 1):
                    # 소스 원 안쪽만 (배경 제외)
                    if (xx - cx) ** 2 + (yy - cy) ** 2 < R2:
                        so = yy * st + xx * ch
                        acc[0] += data[so]; acc[1] += data[so + 1]
                        acc[2] += data[so + 2]; acc[3] += 255
                        n += 1
            if n == 0:
                continue   # 원 밖, 알파 0
            # 원 안쪽 픽셀 평균 → BGRA 저장
            out[o] = acc[2] // n      # B
            out[o + 1] = acc[1] // n  # G
            out[o + 2] = acc[0] // n  # R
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
    c = 5
    def put(x, y):
        if 0 <= x < w and 0 <= y < h:
            o = (y * w + x) * 4
            px[o:o + 3] = bytes(bgr(GLYPH))
            px[o + 3] = 255
    if cname == 'close':
        for i in range(-2, 3):
            put(c + i, c + i); put(c - i, c - i)
            put(c + i, c - i); put(c - i, c + i)
    elif cname == 'minimize':
        for x in range(3, 9):
            put(x, 5); put(x, 6)
    elif cname == 'maximize':
        for x in range(4, 8):
            put(x, 4); put(x, 7)
        for y in range(4, 8):
            put(4, y); put(7, y)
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
    out.append(" * 버튼: refs/.../traffic light buttons.png 위밴드 원을 원형 크롭 축소.")
    out.append(" * 바: #404040 단색. */")
    out.append("")
    out.append("#ifndef TITLEBAR_ASSETS_H")
    out.append("#define TITLEBAR_ASSETS_H")
    out.append("")

    to_header('titlebar', *make_bar(), out)

    for cname in ('close', 'minimize', 'maximize'):
        cx, cy, r = CIRCLES[cname]
        to_header(f'traffic_{cname}', *sample_circle(source, cx, cy, r), out)

    for cname in ('close', 'minimize', 'maximize'):
        to_header(f'glyph_{cname}', BTN, BTN, draw_glyph(cname), out)

    out.append("#endif")
    print("\n".join(out))


if __name__ == "__main__":
    main()