#!/usr/bin/env python3
"""PNG 자르기/확대 — grim이 떠준 스크린샷에서 일부를 떼어 본다.

표준 라이브러리만 쓴다(zlib, struct). PNG는 scanline마다 필터가 걸려 있어
디코드 시 unfilter가 필요하고, 다시 쓸 때는 필터 0으로 쓰면 된다.

사용: crop.py <in.png> <out.png> <x> <y> <w> <h> [scale]
"""
import struct
import sys
import zlib


def read_png(path):
    with open(path, "rb") as f:
        data = f.read()
    if data[:8] != b"\x89PNG\r\n\x1a\n":
        raise SystemExit("PNG가 아님")
    pos = 8
    idat = b""
    width = height = bitdepth = colortype = None
    while pos < len(data):
        (length,) = struct.unpack(">I", data[pos:pos + 4])
        ctype = data[pos + 4:pos + 8]
        chunk = data[pos + 8:pos + 8 + length]
        pos += 12 + length
        if ctype == b"IHDR":
            width, height, bitdepth, colortype = struct.unpack(">IIBB", chunk[:10])
            interlace = chunk[12]
            if interlace != 0:
                raise SystemExit("interlaced는 지원 안 함")
        elif ctype == b"IDAT":
            idat += chunk
        elif ctype == b"IEND":
            break
    if bitdepth != 8:
        raise SystemExit(f"bitdepth {bitdepth}는 지원 안 함")
    channels = {0: 1, 2: 3, 4: 2, 6: 4}.get(colortype)
    if channels is None:
        raise SystemExit(f"colortype {colortype}는 지원 안 함")
    raw = zlib.decompress(idat)
    stride = width * channels
    out = bytearray(height * stride)
    prev = bytearray(stride)
    p = 0
    for y in range(height):
        ftype = raw[p]
        p += 1
        line = bytearray(raw[p:p + stride])
        p += stride
        if ftype == 1:      # Sub
            for i in range(channels, stride):
                line[i] = (line[i] + line[i - channels]) & 0xFF
        elif ftype == 2:    # Up
            for i in range(stride):
                line[i] = (line[i] + prev[i]) & 0xFF
        elif ftype == 3:    # Average
            for i in range(stride):
                a = line[i - channels] if i >= channels else 0
                line[i] = (line[i] + ((a + prev[i]) >> 1)) & 0xFF
        elif ftype == 4:    # Paeth
            for i in range(stride):
                a = line[i - channels] if i >= channels else 0
                b = prev[i]
                c = prev[i - channels] if i >= channels else 0
                pa, pb, pc = abs(b - c), abs(a - c), abs(a + b - 2 * c)
                if pa <= pb and pa <= pc:
                    pr = a
                elif pb <= pc:
                    pr = b
                else:
                    pr = c
                line[i] = (line[i] + pr) & 0xFF
        elif ftype != 0:
            raise SystemExit(f"알 수 없는 필터 {ftype}")
        out[y * stride:(y + 1) * stride] = line
        prev = line
    return width, height, channels, out


def write_png(path, width, height, channels, pixels):
    colortype = {1: 0, 3: 2, 2: 4, 4: 6}[channels]
    raw = bytearray()
    stride = width * channels
    for y in range(height):
        raw.append(0)  # 필터 없음
        raw += pixels[y * stride:(y + 1) * stride]
    def chunk(ctype, payload):
        return (struct.pack(">I", len(payload)) + ctype + payload
                + struct.pack(">I", zlib.crc32(ctype + payload) & 0xFFFFFFFF))
    png = b"\x89PNG\r\n\x1a\n"
    png += chunk(b"IHDR", struct.pack(">IIBBBBB", width, height, 8, colortype, 0, 0, 0))
    png += chunk(b"IDAT", zlib.compress(bytes(raw), 6))
    png += chunk(b"IEND", b"")
    with open(path, "wb") as f:
        f.write(png)


def sample(src, pts):
    width, height, channels, pixels = read_png(src)
    stride = width * channels
    for spec in pts:
        x, y = (int(v) for v in spec.split(","))
        o = y * stride + x * channels
        px = pixels[o:o + channels]
        if channels == 3:
            r, g, b = px
            a = 255
        else:
            r, g, b, a = px
        print(f"({x:4d},{y:4d}) #{r:02x}{g:02x}{b:02x}  rgba({r},{g},{b},{a})")


def main():
    if len(sys.argv) >= 3 and sys.argv[1] == "--sample":
        sample(sys.argv[2], sys.argv[3:])
        return
    if len(sys.argv) < 7:
        raise SystemExit(__doc__)
    src, dst = sys.argv[1], sys.argv[2]
    cx, cy, cw, ch = (int(v) for v in sys.argv[3:7])
    scale = int(sys.argv[7]) if len(sys.argv) > 7 else 1
    width, height, channels, pixels = read_png(src)
    cx = max(0, min(cx, width - 1))
    cy = max(0, min(cy, height - 1))
    cw = max(1, min(cw, width - cx))
    ch = max(1, min(ch, height - cy))
    src_stride = width * channels
    out = bytearray(cw * scale * ch * scale * channels)
    out_stride = cw * scale * channels
    for y in range(ch):
        row = pixels[(cy + y) * src_stride + cx * channels:
                     (cy + y) * src_stride + (cx + cw) * channels]
        if scale == 1:
            out[y * out_stride:(y + 1) * out_stride] = row
        else:
            big = bytearray()
            for x in range(cw):
                px = row[x * channels:(x + 1) * channels]
                big += px * scale
            for s in range(scale):
                base = (y * scale + s) * out_stride
                out[base:base + out_stride] = big
    write_png(dst, cw * scale, ch * scale, channels, out)
    print(f"{src} {width}x{height} -> {dst} {cw * scale}x{ch * scale} (crop {cw}x{ch} @{cx},{cy} scale {scale})")


if __name__ == "__main__":
    main()
