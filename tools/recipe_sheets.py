"""
recipe_sheets.py: how a recipe tool settles its drawings against the committed PNGs.

gen_item_icons.py and gen_fight_art.py each draw a set of sheets with Pillow. This is the
half they share: write every sheet, or with --check, name every one whose PNG is missing or
holds other pixels.
"""

import os
import sys

from PIL import Image


def _drift(path, want):
    """What is wrong with the PNG at `path`, or None when it holds `want`'s pixels."""
    if not os.path.exists(path):
        return "missing"
    have = Image.open(path).convert("RGBA")
    if have.size != want.size or have.tobytes() != want.tobytes():
        return "differs from its recipe"
    return None


def check(tool, sheets):
    """The exit code of --check over `sheets` ({path: image}), saying what drifted."""
    drifted = [(path, _drift(path, want)) for path, want in sheets.items()]
    drifted = [(path, why) for path, why in drifted if why]
    for path, why in drifted:
        print("%s: %s: %s" % (tool, os.path.basename(path), why), file=sys.stderr)
    if drifted:
        print("%s: run tools/%s.py to regenerate" % (tool, tool), file=sys.stderr)
        return 1
    print("%s: %d sheets match" % (tool, len(sheets)))
    return 0


def write(tool, sheets):
    """Save every sheet; the exit code of a plain run."""
    for path, want in sheets.items():
        want.save(path)
    print("%s: wrote %d sheets" % (tool, len(sheets)))
    return 0
