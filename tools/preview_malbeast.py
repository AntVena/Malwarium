#!/usr/bin/env python3
"""Wrap preview_malbeast's P6 PPM into a PNG (stdlib only). Usage: preview_malbeast.py in.ppm out.png"""
import os
import sys

sys.path.insert(0, os.path.dirname(os.path.abspath(__file__)))
from png_io import encode_png  # noqa: E402


def main():
    src, dst = sys.argv[1], sys.argv[2]
    data = open(src, "rb").read()
    assert data[:2] == b"P6", "not a P6 PPM"
    # Parse the header: P6 \n W H \n 255 \n , tolerant of whitespace.
    idx, fields = 2, []
    while len(fields) < 3:
        while data[idx] in b" \t\n\r":
            idx += 1
        start = idx
        while data[idx] not in b" \t\n\r":
            idx += 1
        fields.append(int(data[start:idx]))
    idx += 1  # single whitespace after maxval
    w, h, _maxval = fields
    pix = data[idx:]

    with open(dst, "wb") as f:
        f.write(encode_png(w, h, pix, channels=3))
    print(f"wrote {dst} ({w}x{h})")


if __name__ == "__main__":
    main()
