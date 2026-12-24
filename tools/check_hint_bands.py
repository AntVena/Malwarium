#!/usr/bin/env python3
"""check_hint_bands.py: no footer hint is wider than the canvas it is centred in.

drawHintBand (src/core/ui/widgets.cpp) centres its text across the full 224px active
canvas. A hint one character too long is therefore cut at BOTH ends, and the leading
character is a button letter: the one part of the line a player cannot infer from the
rest. The widget clamps so an overrun loses its tail instead, but a clipped hint is
still a hint that does not say what it means.

Nothing else notices: the string is a literal, the frame still renders, and the loss
is four pixels at each end of a band nobody re-reads once the screen is familiar.

The font is FONT_UI at its 8px cut, monospaced, one cell per character (core/render/
font.h), so a hint's width is exactly 8 * len, and this needs no renderer to measure
it. It reads the literals where they are written, so there is no second list to keep
in step.

Registered as the `hint_bands` ctest (CMakeLists.txt); exits non-zero and names every
hint that overruns, with the width it needs.
"""
import re
import sys
from pathlib import Path

SRC = Path(__file__).resolve().parent.parent / "src"

# core/render/font.h: every glyph is one 8x8 cell and advances 8px.
ADVANCE = 8
# core/render/canvas.h: the active canvas the band spans.
ACTIVE_W = 224

COMMENT = re.compile(r"//[^\n]*|/\*.*?\*/", re.S)
# One string as the compiler sees it: neighbouring literals are a single string.
STRING = re.compile(r'"(?:[^"\\\n]|\\.)*"(?:\s*"(?:[^"\\\n]|\\.)*")*')
PIECE = re.compile(r'"((?:[^"\\]|\\.)*)"')
# A statement that puts a string in the band: the call itself, or anything filling a
# variable named for it.
TO_BAND = re.compile(r"\bdrawHintBand\s*\([^;]*;|\b\w*[hH]int\w*\s*=[^;]*;"
                     r"|\bsnprintf\s*\(\s*\w*[hH]int[^;]*;")
# ...and a string that reads as one wherever it stands (a content row, a helper's return):
# button letters, then a second instruction two spaces on.
READS_AS_HINT = re.compile(r"(?:HOLD )?(?:A\+C|[ABC])(?:/[ABC])* [A-Z0-9%].*  +(?:HOLD |A\+C |[ABC])")


def hints():
    """(file, line, text) for every string bound for the hint band."""
    for src in sorted([*SRC.rglob("*.cpp"), *SRC.rglob("*.h")]):
        if "generated" in src.parts:
            continue
        code = COMMENT.sub(lambda m: "\n" * m.group().count("\n"), src.read_text())
        bound = [m.span() for m in TO_BAND.finditer(code)]
        for m in STRING.finditer(code):
            text = "".join(PIECE.findall(m.group()))
            if READS_AS_HINT.match(text) or any(a <= m.start() < b for a, b in bound):
                yield src, code.count("\n", 0, m.start()) + 1, text


def main() -> int:
    over = []
    found = list(hints())
    for src, line, s in found:
        width = len(s) * ADVANCE
        if width > ACTIVE_W:
            rel = src.relative_to(SRC.parent)
            over.append(
                f"  {rel}:{line}: {width}px ({len(s)} chars), over the "
                f"{ACTIVE_W // ADVANCE}-char ceiling\n"
                f"      {s!r}"
            )

    if over:
        print("hint bands wider than the canvas (they are cut at both ends):")
        print("\n".join(over))
        return 1
    print(f"hint bands ok: {len(found)} fit")
    return 0


if __name__ == "__main__":
    sys.exit(main())
