#!/usr/bin/env python3
"""Fail if any engine source invents a colour instead of asking the palette for one.

This is the check behind a promise: that adding a whole new theme. A
colourblind-friendly set, a high-contrast set: is a block in assets/PAL_CORE.json
and a choice of index, never a sweep through the screens. That promise only holds
while EVERY colour reaches the framebuffer through palColor() (core/render/palette.h),
because that one indirection is where a theme is substituted. A single literal
sneaks past it, and from then on the interface has a colour that no theme can move.

What counts as inventing one:

  * rgb565(...) built purely from number literals: a new colour out of thin air.
  * an Rgb565 set to a number, however it is written. Zero is allowed: it is how a field
    that means "none" starts out.
  * a 16-bit hex literal as an argument to something that draws.

What is fine, and common:

  * palColor(Pal::X) and anything in core/ui/theme.h built on it.
  * rgb565(...) DERIVED from an existing colour: dimming, lerping, ramping. Those
    move with their source, so they follow a theme swap for free.

Run: python3 tools/check_palette_bindings.py
"""
import re
import sys
from pathlib import Path

REPO = Path(__file__).resolve().parent.parent

# The generated palette (src/generated) is the one place a literal belongs: it IS the table.
ROOTS = ["src/core", "src/platform"]

COMMENT = re.compile(r"//[^\n]*|/\*.*?\*/", re.S)
NUMBER = r"(?:0[xX][0-9a-fA-F]+|\d+)"
INVENTED = (
    # An argument list with no name in it: a cast or a variable means it came from a colour.
    re.compile(rf"\brgb565\s*\((?:\s|{NUMBER}|[-+*/,()])*\)"),
    re.compile(rf"\bRgb565\s+\w+\s*[={{]\s*(?!0\b){NUMBER}\b"),
    re.compile(r"\b(?:draw|fill|stroke|set|clear)\w*\s*\([^;{}]*\b0[xX][0-9a-fA-F]{4}\b[^;{}]*\)"),
)


def offenders():
    for root in ROOTS:
        for path in sorted(Path(REPO, root).rglob("*")):
            if path.suffix not in (".c", ".cpp", ".h", ".hpp"):
                continue
            # Comments go, their line breaks stay, so a hit still knows its line.
            code = COMMENT.sub(lambda m: "\n" * m.group().count("\n"),
                               path.read_text(encoding="utf-8", errors="replace"))
            for pattern in INVENTED:
                for m in pattern.finditer(code):
                    yield (path.relative_to(REPO), code.count("\n", 0, m.start()) + 1,
                           " ".join(m.group().split()))


def main():
    found = list(offenders())
    if not found:
        print("check_palette_bindings: ok: every colour comes from palColor()")
        return 0
    print("check_palette_bindings: colours that no theme can reach:\n")
    for path, line, text in found:
        print(f"  {path}:{line}  {text}")
    print(
        "\nBind these to a PAL_CORE role token (core/render/palette.h), or map the "
        "concept in core/ui/theme.h if it is a game meaning rather than a role."
    )
    return 1


if __name__ == "__main__":
    sys.exit(main())
