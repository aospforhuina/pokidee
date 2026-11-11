#!/usr/bin/env python3
"""이미지에서 색 경계를 찾아 수치를 뽑는다.

사용: analyze.py <png> col <x> [y0 y1]   — 세로 스캔, 색이 바뀌는 y를 출력
      analyze.py <png> row <y> [x0 x1]   — 가로 스캔
      analyze.py <png> box               — 전체에서 배경과 다른 영역의 경계 추정
"""
import os
import sys

sys.path.insert(0, os.path.dirname(os.path.abspath(__file__)))
from crop import read_png  # noqa: E402


def px(pixels, stride, ch, x, y):
    o = y * stride + x * ch
    return tuple(pixels[o:o + ch])


def scan(src, axis, fixed, lo, hi):
    w, h, ch, data = read_png(src)
    stride = w * ch
    prev = None
    for v in range(lo, hi):
        x, y = (fixed, v) if axis == "col" else (v, fixed)
        if not (0 <= x < w and 0 <= y < h):
            continue
        c = px(data, stride, ch, x, y)
        if prev is None or c != prev:
            alpha = f" a={c[3]}" if len(c) > 3 else ""
            print(f"{axis}={fixed} {('y' if axis == 'col' else 'x')}={v:5d}  "
                  f"#{c[0]:02x}{c[1]:02x}{c[2]:02x}{alpha}")
            prev = c


if __name__ == "__main__":
    src = sys.argv[1]
    mode = sys.argv[2]
    if mode == "box":
        w, h, ch, data = read_png(src)
        print(f"{src}: {w}x{h} ch={ch}")
        raise SystemExit(0)
    fixed = int(sys.argv[3])
    w, h, ch, _ = read_png(src)
    lim = w if mode == "col" else h
    lo = int(sys.argv[4]) if len(sys.argv) > 4 else 0
    hi = int(sys.argv[5]) if len(sys.argv) > 5 else lim
    scan(src, mode, fixed, lo, hi)
