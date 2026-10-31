"""Tiny PNG reader/writer in pure Python (no Pillow needed).

Reads 8-bit non-interlaced PNGs (gray, RGB, RGBA, palette) into RGBA rows and writes RGBA PNGs.
Used by MakeUIArt.py for the pixel-art HUD textures.
"""

import struct
import zlib


def read_png(path):
    """Returns (width, height, pixels) where pixels[y][x] = (r, g, b, a)."""
    with open(path, "rb") as handle:
        data = handle.read()
    if data[:8] != b"\x89PNG\r\n\x1a\n":
        raise ValueError(f"{path} is not a PNG")

    offset = 8
    width = height = 0
    bitdepth = colortype = interlace = 0
    palette = []
    transparency = b""
    compressed = b""
    while offset < len(data):
        length = struct.unpack(">I", data[offset:offset + 4])[0]
        kind = data[offset + 4:offset + 8]
        body = data[offset + 8:offset + 8 + length]
        offset += 12 + length
        if kind == b"IHDR":
            width, height, bitdepth, colortype, _, _, interlace = struct.unpack(">IIBBBBB", body)
        elif kind == b"PLTE":
            palette = [tuple(body[i:i + 3]) for i in range(0, len(body), 3)]
        elif kind == b"tRNS":
            transparency = body
        elif kind == b"IDAT":
            compressed += body
        elif kind == b"IEND":
            break

    if bitdepth != 8 or interlace != 0:
        raise ValueError(f"{path}: only 8-bit non-interlaced PNGs are supported")
    channels = {0: 1, 2: 3, 3: 1, 4: 2, 6: 4}[colortype]
    stride = width * channels
    raw = zlib.decompress(compressed)

    rows = []
    previous = bytearray(stride)
    position = 0
    for _ in range(height):
        method = raw[position]
        line = bytearray(raw[position + 1:position + 1 + stride])
        position += 1 + stride
        for i in range(stride):
            left = line[i - channels] if i >= channels else 0
            up = previous[i]
            upleft = previous[i - channels] if i >= channels else 0
            if method == 1:
                line[i] = (line[i] + left) & 255
            elif method == 2:
                line[i] = (line[i] + up) & 255
            elif method == 3:
                line[i] = (line[i] + ((left + up) >> 1)) & 255
            elif method == 4:
                guess = left + up - upleft
                pa, pb, pc = abs(guess - left), abs(guess - up), abs(guess - upleft)
                pick = left if pa <= pb and pa <= pc else (up if pb <= pc else upleft)
                line[i] = (line[i] + pick) & 255
        rows.append(line)
        previous = line

    pixels = []
    for line in rows:
        row = []
        for x in range(width):
            if colortype == 6:
                row.append(tuple(line[x * 4:x * 4 + 4]))
            elif colortype == 2:
                row.append(tuple(line[x * 3:x * 3 + 3]) + (255,))
            elif colortype == 0:
                row.append((line[x],) * 3 + (255,))
            elif colortype == 4:
                row.append((line[x * 2],) * 3 + (line[x * 2 + 1],))
            else:
                index = line[x]
                alpha = transparency[index] if index < len(transparency) else 255
                row.append(palette[index] + (alpha,))
        pixels.append(row)
    return width, height, pixels


def write_png(path, width, height, pixels):
    """Writes pixels[y][x] = (r, g, b, a) as an RGBA PNG."""
    raw = bytearray()
    for y in range(height):
        raw.append(0)
        for x in range(width):
            raw.extend(pixels[y][x])

    def chunk(kind, body):
        return struct.pack(">I", len(body)) + kind + body + struct.pack(">I", zlib.crc32(kind + body) & 0xFFFFFFFF)

    header = struct.pack(">IIBBBBB", width, height, 8, 6, 0, 0, 0)
    with open(path, "wb") as handle:
        handle.write(b"\x89PNG\r\n\x1a\n" + chunk(b"IHDR", header) + chunk(b"IDAT", zlib.compress(bytes(raw), 9)) + chunk(b"IEND", b""))
