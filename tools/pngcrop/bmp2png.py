#!/usr/bin/env python3
"""BMP → PNG 변환 (표준 라이브러리만).

이 파일의 BMP는 bfOffBits가 14로 잘못 적혀 있어서(cropper가 만든 듯) 헤더를
믿지 않고 **파일 끝에서 w*h*bpp/8 바이트**를 픽셀 데이터로 취한다.
"""
import os
import struct
import sys

sys.path.insert(0, os.path.dirname(os.path.abspath(__file__)))
from crop import write_png  # noqa: E402


def convert(src, dst):
    d = open(src, "rb").read()
    if d[:2] != b"BM":
        raise SystemExit("BMP가 아님")
    hdrsize = struct.unpack("<I", d[14:18])[0]
    w, h = struct.unpack("<ii", d[18:26])
    bpp = struct.unpack("<H", d[28:30])[0]
    comp = struct.unpack("<I", d[30:34])[0]
    topdown = h < 0
    h = abs(h)
    if bpp not in (24, 32):
        raise SystemExit(f"bpp {bpp}는 지원 안 함")

    # BI_BITFIELDS면 마스크를 읽어 채널 순서를 알아낸다. 아니면 BGR(A) 기본값.
    if comp == 3 and hdrsize >= 40:
        off = 14 + 40
        rm, gm, bm, am = struct.unpack("<IIII", d[off:off + 16])
    else:
        if bpp == 32:
            rm, gm, bm, am = 0x00FF0000, 0x0000FF00, 0x000000FF, 0xFF000000
        else:
            rm, gm, bm, am = 0x00FF0000, 0x0000FF00, 0x000000FF, 0

    def shift_scale(mask):
        if mask == 0:
            return 0, 0
        s = (mask & -mask).bit_length() - 1
        m = mask >> s
        return s, 255.0 / m

    rs, rk = shift_scale(rm)
    gs, gk = shift_scale(gm)
    bs, bk = shift_scale(bm)
    as_, ak = shift_scale(am)

    nbytes = w * h * (bpp // 8)
    px = d[-nbytes:]  # 헤더 오프셋을 믿지 않는다
    step = bpp // 8
    out = bytearray(w * h * 4)
    for y in range(h):
        sy = y if topdown else (h - 1 - y)
        srow = sy * w * step
        drow = y * w * 4
        for x in range(w):
            o = srow + x * step
            v = int.from_bytes(px[o:o + 4].ljust(4, b"\0"), "little")
            r = int(((v & rm) >> rs) * rk + 0.5)
            g = int(((v & gm) >> gs) * gk + 0.5)
            b = int(((v & bm) >> bs) * bk + 0.5)
            a = int(((v & am) >> as_) * ak + 0.5) if am else 255
            p = drow + x * 4
            out[p] = r
            out[p + 1] = g
            out[p + 2] = b
            out[p + 3] = a
    write_png(dst, w, h, 4, out)
    print(f"{src} -> {dst}  {w}x{h} bpp={bpp} comp={comp} "
          f"masks=({rm:#x},{gm:#x},{bm:#x},{am:#x})")


if __name__ == "__main__":
    convert(sys.argv[1], sys.argv[2])
