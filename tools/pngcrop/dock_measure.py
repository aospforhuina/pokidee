#!/usr/bin/env python3
"""Mojave 독 실측 — 배경화면(남색 디더)과 독 배경(중성 검정)을 색으로 구분한다.

사용: dock_measure.py <png>
"""
import os
import sys

sys.path.insert(0, os.path.dirname(os.path.abspath(__file__)))
from crop import read_png  # noqa: E402


def neutral_dark(p):
    """독 배경(#0f0f0f 계열): 무채색이고 어둡다."""
    r, g, b = p[0], p[1], p[2]
    return max(r, g, b) - min(r, g, b) <= 14 and max(r, g, b) <= 90


def colorful(p):
    """아이콘: 채도가 있거나 밝다."""
    r, g, b = p[0], p[1], p[2]
    return (max(r, g, b) - min(r, g, b) > 20) or max(r, g, b) > 120


def main(src):
    w, h, ch, data = read_png(src)
    stride = w * ch

    def at(x, y):
        o = y * stride + x * ch
        return data[o:o + ch]

    print(f"이미지 {w}x{h}")

    # 1) 독이 차지하는 행 범위
    rowcount = [sum(1 for x in range(w) if neutral_dark(at(x, y))) for y in range(h)]
    thresh = w * 0.30
    band = [y for y in range(h) if rowcount[y] > thresh]
    if not band:
        raise SystemExit("독 배경을 못 찾음 (임계값 조정 필요)")
    y0, y1 = band[0], band[-1]
    print(f"\n독 세로: y {y0}..{y1}  (높이 {y1 - y0 + 1})")

    # 2) 독의 좌우 범위 — 밴드 안에서 중성 어두운 픽셀이 있는 열
    colcount = [sum(1 for y in range(y0, y1 + 1) if neutral_dark(at(x, y)))
                for x in range(w)]
    ct = (y1 - y0 + 1) * 0.25
    cols = [x for x in range(w) if colcount[x] > ct]
    x0, x1 = cols[0], cols[-1]
    print(f"독 가로: x {x0}..{x1}  (너비 {x1 - x0 + 1})")

    # 3) 아이콘 — 밴드 안에서 '색 있는' 픽셀이 많은 열의 연속 구간
    icon_cols = [sum(1 for y in range(y0, y1 + 1) if colorful(at(x, y)))
                 for x in range(w)]
    it = (y1 - y0 + 1) * 0.25
    runs, start = [], None
    for x in range(x0, x1 + 1):
        on = icon_cols[x] > it
        if on and start is None:
            start = x
        elif not on and start is not None:
            runs.append((start, x - 1))
            start = None
    if start is not None:
        runs.append((start, x1))
    runs = [r for r in runs if r[1] - r[0] + 1 >= 8]

    print(f"\n아이콘 {len(runs)}개")
    centers = []
    for i, (a, b) in enumerate(runs):
        centers.append((a + b) / 2)
        print(f"  {i + 1:2d}: x {a:5d}..{b:5d}  너비 {b - a + 1:3d}  중심 {(a + b) / 2:7.1f}")
    if len(centers) > 1:
        gaps = [centers[i + 1] - centers[i] for i in range(len(centers) - 1)]
        print(f"\n중심 간격: {[round(g, 1) for g in gaps]}")
        print(f"평균 간격: {sum(gaps) / len(gaps):.2f}")

    # 4) 독 배경색 표본 (아이콘이 없는 좌측 여백)
    print(f"\n독 배경색 표본 (x={x0 + 4}):")
    for y in range(y0, min(y0 + 6, y1 + 1)):
        p = at(x0 + 4, y)
        print(f"  y={y}: #{p[0]:02x}{p[1]:02x}{p[2]:02x} a={p[3]}")
    print(f"  중앙 y={(y0 + y1) // 2}: "
          f"#{at(x0 + 4, (y0 + y1) // 2)[0]:02x}"
          f"{at(x0 + 4, (y0 + y1) // 2)[1]:02x}"
          f"{at(x0 + 4, (y0 + y1) // 2)[2]:02x}")


if __name__ == "__main__":
    main(sys.argv[1])
