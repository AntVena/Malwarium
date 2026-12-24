"""
png_io.py: read and write the one PNG form this repo's art is stored in.

8-bit, non-interlaced, and standard library only: the gates run the art tools with --check,
so a fresh clone with a stock Python 3 has to be able to. Every tool that needs no imaging
library reads and writes through here.
"""

import struct
import zlib

SIGNATURE = b"\x89PNG\r\n\x1a\n"
COLOUR_TYPE = {3: 2, 4: 6}   # channels per pixel -> PNG colour type (RGB, RGBA)


def _chunk(tag, body):
    return (struct.pack(">I", len(body)) + tag + body
            + struct.pack(">I", zlib.crc32(tag + body) & 0xFFFFFFFF))


def encode_png(w, h, pixels, channels=4):
    """PNG bytes for `pixels`, row by row from the top, `channels` bytes each."""
    stride = w * channels
    raw = bytearray()
    for y in range(h):
        raw.append(0)   # filter: none
        raw += pixels[y * stride:(y + 1) * stride]
    head = struct.pack(">IIBBBBB", w, h, 8, COLOUR_TYPE[channels], 0, 0, 0)
    return (SIGNATURE + _chunk(b"IHDR", head)
            + _chunk(b"IDAT", zlib.compress(bytes(raw), 9)) + _chunk(b"IEND", b""))


def _paeth(a, b, c):
    p = a + b - c
    pa, pb, pc = abs(p - a), abs(p - b), abs(p - c)
    if pa <= pb and pa <= pc:
        return a
    if pb <= pc:
        return b
    return c


def png_size(path):
    """Return (width, height) from a PNG's IHDR, without decoding pixels.

    Consumed by tools/gen_pedia_data.py, which needs each sheet's pixel size to
    describe the same frame grid to the web 'Pedia that frame_width()/frame_rows()
    cut for the firmware, but has no use for the pixels themselves.
    """
    with open(path, "rb") as f:
        head = f.read(24)
    if head[:8] != SIGNATURE or head[12:16] != b"IHDR":
        raise ValueError(f"{path}: not a PNG")
    return struct.unpack(">II", head[16:24])


def _read_rgba_chunks(path):
    """-> (width, height, the inflated scanlines), refusing any PNG that is not 8-bit RGBA."""
    with open(path, "rb") as f:
        data = f.read()
    if data[:8] != SIGNATURE:
        raise ValueError(f"{path}: not a PNG")
    pos = 8
    width = height = bitdepth = colortype = interlace = None
    idat = bytearray()
    while pos < len(data):
        (length,) = struct.unpack(">I", data[pos:pos + 4])
        ctype = data[pos + 4:pos + 8]
        chunk = data[pos + 8:pos + 8 + length]
        pos += 12 + length  # length + type + data + crc
        if ctype == b"IHDR":
            width, height, bitdepth, colortype, _comp, _filt, interlace = \
                struct.unpack(">IIBBBBB", chunk)
        elif ctype == b"IDAT":
            idat += chunk
        elif ctype == b"IEND":
            break
    if bitdepth != 8 or colortype != 6 or interlace != 0:
        raise ValueError(
            f"{path}: unsupported PNG (bd={bitdepth} ct={colortype} "
            f"interlace={interlace}); expected 8-bit RGBA non-interlaced")
    return width, height, zlib.decompress(bytes(idat))


def _unfilter(ftype, line, prev, bpp):
    """Undo one scanline's filter in place, against the finished line above it."""
    if ftype == 1:            # Sub
        for i in range(bpp, len(line)):
            line[i] = (line[i] + line[i - bpp]) & 0xFF
    elif ftype == 2:          # Up
        for i in range(len(line)):
            line[i] = (line[i] + prev[i]) & 0xFF
    elif ftype == 3:          # Average
        for i in range(len(line)):
            a = line[i - bpp] if i >= bpp else 0
            line[i] = (line[i] + ((a + prev[i]) >> 1)) & 0xFF
    elif ftype == 4:          # Paeth
        for i in range(len(line)):
            a = line[i - bpp] if i >= bpp else 0
            c = prev[i - bpp] if i >= bpp else 0
            line[i] = (line[i] + _paeth(a, prev[i], c)) & 0xFF
    elif ftype != 0:
        raise ValueError(f"bad PNG filter type {ftype}")


def decode_png_rgba(path):
    """Return (width, height, bytearray of RGBA rows top-to-bottom)."""
    width, height, raw = _read_rgba_chunks(path)
    bpp = 4                       # RGBA
    stride = width * bpp
    out = bytearray()
    prev = bytearray(stride)
    for y in range(height):
        at = y * (stride + 1)     # each scanline follows its filter byte
        line = bytearray(raw[at + 1:at + 1 + stride])
        _unfilter(raw[at], line, prev, bpp)
        out += line
        prev = line
    return width, height, out
