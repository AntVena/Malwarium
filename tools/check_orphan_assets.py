#!/usr/bin/env python3
"""Fail if any compiled asset has nothing that can draw it.

assets/ IS the atlas (tools/gen_assets.py), so every PNG under it is
RGB565 data linked into the firmware whether or not a single line of code names it.
Art drawn ahead of the content that would use it therefore costs flash silently and
forever. This is the guard: run it and the tree can't quietly refill with sprites for
creatures nobody added.

    python3 tools/check_orphan_assets.py            # report + non-zero on orphans
    python3 tools/check_orphan_assets.py --list     # just print the orphan names

Park an orphan in assets/_attic/ (untracked, not compiled: see its README), or give
it a consumer. An asset can be consumed three ways, all of which count here:

  1. Named in the engine's or a platform's code, as `ASSET_<NAME>` or as a "<NAME>" string
     on a content row (a CreatureDef spriteName, a CombatEnemy sprite), or in the 'Pedia's
     data. A comment is no consumer, nor is a test, nor the tool that draws the sheet:
     each of those names art whether or not anything shows it.
  2. Built at draw time from a content id: `derivedSprite("ICON_ITEM_", id)` and its
     siblings. Those names never appear literally anywhere, so they're resolved here
     against the actual ids.
  3. Listed in KEEP below, for art that is deliberately compiled without a caller.

Content ids come from web/data/pedia_data.js rather than a build, so this runs on a
clean checkout. `make pedia-check` is what keeps that file honest.
"""

import argparse
import json
import os
import re
import sys
from pathlib import Path

REPO = os.path.dirname(os.path.dirname(os.path.abspath(__file__)))

# Which PNGs are compiled is gen_assets.py's fact, not one to restate here.
sys.path.insert(0, os.path.dirname(os.path.abspath(__file__)))
import gen_assets

# Compiled deliberately, with no caller: do not report these.
KEEP = {
    # The stand-in a creature is wired to while its real art doesn't exist yet. One
    # per lifecycle stage, kept as a complete set: the stage that happens to have no
    # undrawn creature TODAY is the one that will need it for the next line, and the
    # set is what lets content land before art.
    "SPR_PET_GENERIC_EGG",
    "SPR_PET_GENERIC_PROCESS",
    "SPR_PET_GENERIC_SCRIPT",
    "SPR_PET_GENERIC_DAEMON",
    # Nothing else. Art drawn ahead of the feature that will draw it belongs here while
    # it waits, but every entry is a check the tree stops making, so an exception earns
    # its place only for as long as there is genuinely no consumer to point at.
}

CODE_DIRS = ["src/core", "src/platform", "include"]
PEDIA_DATA = os.path.join("web", "data", "pedia_data.js")

ASSET_TOKEN = re.compile(r"(?:ASSET_)?((?:SPR|ICON|UI|BG|FX|CAP|ANIM|FONT|PAL)_[A-Z0-9_]+)")
COMMENT = re.compile(r"//[^\n]*|/\*.*?\*/", re.S)

# Every prefix the engine hands derivedSprite(), and the ids that go after it.
DERIVED = {
    "ICON_ITEM_": lambda data: ids(data["items"]),
    "ICON_MOD_": lambda data: ids(data["mods"]),
    "ICON_MOVE_": lambda data: ids(data["moves"]),
    "ICON_LINE_": lambda data: {row["line"] for row in data["creatures"]},
    "UI_STRIKE_": lambda data: {row["line"] for row in data["creatures"]},
    "ICON_SECTOR_": lambda data: area_ids(),
}
DERIVED_CALL = re.compile(r'derivedSprite\(\s*"(\w+)"')


def ids(rows):
    return {row["id"] for row in rows}


def compiled_assets():
    """Exactly what gets compiled, asked of the tool that compiles it."""
    return list(gen_assets.asset_paths())


def area_ids():
    """The ladder's areas, by the id that opens each row: the 'Pedia doesn't carry them."""
    rows = Path(REPO, "src/core/content/areas").glob("*/area.cpp")
    return {i for f in rows for i in re.findall(r'const AreaDef \w+ = \{\s*"(\w+)"', f.read_text())}


def engine_code():
    """The hand-written C++ with its comments out. src/generated/ is not in it: that is built
    FROM assets/ and names every one."""
    for top in CODE_DIRS:
        for path in sorted(Path(REPO, top).rglob("*")):
            if path.suffix in (".h", ".cpp"):
                yield COMMENT.sub("", path.read_text(encoding="utf-8"))


def referenced_assets():
    code = "\n".join(engine_code())
    names = set(ASSET_TOKEN.findall(code))
    names |= set(ASSET_TOKEN.findall(Path(REPO, PEDIA_DATA).read_text(encoding="utf-8")))

    data = pedia_data()
    for prefix in set(DERIVED_CALL.findall(code)):
        if prefix not in DERIVED:
            sys.exit(f"derivedSprite(\"{prefix}\") has no row in DERIVED, so nothing here "
                     "knows which ids it is asked for")
        names |= {prefix + i.upper() for i in DERIVED[prefix](data)}
    return names


def pedia_data():
    path = os.path.join(REPO, PEDIA_DATA)
    with open(path, encoding="utf-8") as fh:
        text = fh.read()
    body = re.sub(r"^.*?window\.PEDIA_DATA\s*=\s*", "", text, count=1, flags=re.S)
    return json.loads(body.rstrip().rstrip(";"))


def main():
    ap = argparse.ArgumentParser(description=__doc__,
                                 formatter_class=argparse.RawDescriptionHelpFormatter)
    ap.add_argument("--list", action="store_true",
                    help="print orphan names only, one per line")
    args = ap.parse_args()

    compiled = compiled_assets()
    refs = referenced_assets()
    orphans = [a for a in compiled if a not in refs and a not in KEEP]

    if args.list:
        print("\n".join(orphans))
        return 1 if orphans else 0

    if not orphans:
        print(f"no orphan assets ({len(compiled)} compiled, {len(KEEP)} kept by name)")
        return 0

    print(f"{len(orphans)} compiled asset(s) have no consumer, costing flash:\n")
    for a in orphans:
        print(f"  {a}")
    print("\nGive each one a consumer, or move it to assets/_attic/ "
          "(untracked, not compiled).")
    return 1


if __name__ == "__main__":
    sys.exit(main())
