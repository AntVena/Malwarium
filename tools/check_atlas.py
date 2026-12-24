#!/usr/bin/env python3
"""Hold every compiled sheet, as the engine reads it back, against the PNG it was drawn in.

gen_assets.py packs each sheet into whichever of four forms is smallest and sprite.h unpacks
it, in two languages. A mistake in either half draws a wrong picture that both halves agree
on, so this goes round the pair: the PNG on one side, build/dump_atlas (the engine's own
accessors) on the other.

    python3 tools/check_atlas.py       after a build; non-zero, naming each sheet that differs
"""
import os
import subprocess
import sys

sys.path.insert(0, os.path.dirname(os.path.abspath(__file__)))
import gen_assets
from png_io import decode_png_rgba

DUMP = os.path.join(gen_assets.REPO, "build", "dump_atlas")
FACINGS = ("None", "Right", "Left")
BLANK = b"\0\0\0"


def drawn(path):
    """(w, h, RGB565 and coverage per pixel) from the PNG. What colour a see-through pixel
    is stored in is nobody's business, so each reads as nothing."""
    w, h, px = decode_png_rgba(path)
    out = bytearray()
    for i in range(0, len(px), 4):
        r, g, b, a = px[i:i + 4]
        c = (r & 0xF8) << 8 | (g & 0xFC) << 3 | b >> 3
        out += bytes((c >> 8, c & 0xFF, a)) if a else BLANK
    return w, h, bytes(out)


def read_back(hexed):
    raw = bytes.fromhex(hexed)
    return b"".join(raw[i:i + 3] if raw[i + 2] else BLANK for i in range(0, len(raw), 3))


def fault(name, fields, hexed, path):
    """What the engine has wrong about this sheet, or None."""
    sheet_w, h, frame_w, frames, rows, x0, x1, facing = fields
    w, png_h, want = drawn(path)
    if (sheet_w, h * rows, frame_w * frames) != (w, png_h, w):
        return f"{frames}x{rows} cells of {frame_w}x{h} do not make a {w}x{png_h} sheet"
    if FACINGS[facing] != gen_assets.FACING.get(name, "None"):
        return f"faces {FACINGS[facing]}"
    got = read_back(hexed)
    wrong = [i // 3 for i in range(0, len(want), 3) if got[i:i + 3] != want[i:i + 3]]
    if wrong:
        y, x = divmod(wrong[0], w)
        return f"{len(wrong)} pixels differ, the first at {x},{y}"
    columns = {i % w % frame_w for i in range(w * png_h) if want[i * 3 + 2]}
    span = (min(columns), max(columns) + 1) if columns else (0, frame_w)
    return None if (x0, x1) == span else f"drawn band is {span}, stored as {(x0, x1)}"


def main():
    # Its stderr is left on the terminal: a read off the end of a sheet is reported there.
    dump = subprocess.run([DUMP], stdout=subprocess.PIPE, text=True)
    if dump.returncode:
        return dump.returncode
    out = dump.stdout.splitlines()
    paths = gen_assets.asset_paths()
    faults = []
    for head, hexed in zip(out[::2], out[1::2]):
        name, *fields = head.split()
        path = paths.pop(name, None)
        why = fault(name, [int(f) for f in fields], hexed,
                    os.path.join(gen_assets.REPO, path)) if path else "has no PNG"
        if why:
            faults.append(f"{name}: {why}")
    faults += [f"{name}: not in the build" for name in paths]
    print("\n".join(faults) or f"atlas ok: {len(out) // 2} sheets read back as drawn")
    return 1 if faults else 0


if __name__ == "__main__":
    sys.exit(main())
