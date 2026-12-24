#!/usr/bin/env python3
"""gen_pedia_data.py: regenerate web/data/pedia_data.js from the firmware content tables.

Source:
  tools/dump_content.cpp (compiled)       -> every table on the site

The tables arrive as JSON from the firmware's OWN code rather than being re-parsed here,
because a regex over an initializer list has to index each row's fields by position, so
reordering a struct field silently changes what the site publishes, and because descriptions are templates the firmware expands from each row's magnitudes
(core/content/effect_text.h). Running the device's expander is the only way the site's
numbers cannot disagree with the device's. `make pedia` compiles the tool first; point
--dump-content elsewhere to use a build you already have.

Creature snarky hints + infosec context ride along on each CreatureDef row
(creatures/<line>/line.h owns them: the game is the single source of truth for its own
flavour text, the same way ItemDef carries `effect`). Do NOT re-key copy here.

Also COPIES every asset the generated data references into the served bundle
(web/assets/), so the site can never reference art the card doesn't carry. Pass
--no-sync-assets to write only the data file.

Usage (from the repo root):
  python3 tools/gen_pedia_data.py [--repo .] [--out web/data/pedia_data.js]

Add a creature/item/move to its content_*.cpp table, run `make pedia` (which rebuilds
the dump tool first), done: the 'Pedia stays in sync. If a creature row has no hint the
script emits a TODO hint and warns.
"""
import argparse, filecmp, json, shutil, subprocess, sys
from pathlib import Path

# The frame grid a sprite sheet is cut on is gen_assets.py's fact (it is what the
# firmware renders), so read it from there rather than restating it here.
sys.path.insert(0, str(Path(__file__).resolve().parent))
import gen_assets
import png_io

STAGE = {"BootSector": (1, "Boot Sector"), "Process": (2, "Process"),
         "Script": (3, "Script"), "Daemon": (4, "Daemon")}

_ATLAS = {}


def asset_path(repo, name):
    """Where `name`.png lives in the bundle, or None if nothing compiles it.

    Which PNGs exist and where they sit is gen_assets.py's fact: assets/ is filed
    into subfolders for readability while an asset's id stays its basename, so the
    site asks rather than composing a path. That is also what stops the two from
    drifting: the site can only ever show art the firmware carries.
    """
    key = str(repo)
    if key not in _ATLAS:
        _ATLAS[key] = gen_assets.asset_paths(repo)
    return _ATLAS[key].get(name)


def sprite_geometry(repo, name, warnings):
    """Locate `name`.png and describe its frame grid for web/app.js.

    Returns the bundle-relative path plus the CELL size (one frame: what the site
    shows) and the SHEET size (the whole image: what the site scales the background
    to). Both are needed: a sheet is a grid of frames, so sizing the background by
    the cell alone squashes the whole strip into one frame's box.
    """
    rel = asset_path(repo, name)
    if rel:
        w, h = png_io.png_size(repo / rel)
        fw = gen_assets.frame_width(name, w)
        rows = gen_assets.frame_rows(name, h)
        return {"sprite": rel,
                "cellW": fw, "cellH": h // rows, "sheetW": w, "sheetH": h}
    warnings.append(f"sprite '{name}' has no PNG anywhere under assets/")
    return {"sprite": f"assets/sprites/{name}.png", "cellW": 56, "cellH": 48,
            "sheetW": 56, "sheetH": 48}


def sync_assets(repo, data, dest, warnings):
    """Copy every asset the generated data references into the served bundle.

    The site is served from a card that carries only what was staged onto it, so an
    asset that exists in the repo but not in `dest` renders as nothing. Driving the
    copy off the reference set is what keeps the two from drifting: an art path that
    appears in the data is, by construction, in the bundle.

    The sweep runs both ways. A sprite that gets renamed or retired stops being
    referenced but doesn't stop EXISTING, so without the prune below the bundle only
    ever grows, quietly carrying art nothing draws onto a card with finite room. Only
    .png files are pruned: PAL_CORE.json and anything else hand-staged in the bundle
    isn't reference-driven and isn't ours to remove.
    """
    refs = {c["sprite"] for c in data["creatures"]}
    refs |= {b["sprite"] for b in data["malbeasts"]}
    refs |= set(data["meta"]["lineIcons"].values())
    refs.add(data["meta"]["lockIcon"])
    for group in ("items", "mods", "moves", "achievements"):
        refs |= {e["icon"] for e in data[group]}
    # A row whose glyph resolved to nothing carries None here, and the caller has ALREADY
    # warned about it by name (build_achievements). Drop it rather than
    # sorting it against the real paths: a missing icon is a gap in assets/, which is a
    # warning, and it must not take the whole bundle down with it.
    refs.discard(None)
    copied = 0
    for rel in sorted(refs):
        src, dst = repo / rel, dest / rel
        if not src.exists():
            warnings.append(f"referenced asset '{rel}' does not exist in the repo")
            continue
        if dst.exists() and filecmp.cmp(src, dst, shallow=False):
            continue
        dst.parent.mkdir(parents=True, exist_ok=True)
        shutil.copyfile(src, dst)
        copied += 1

    kept = {(dest / rel).resolve() for rel in refs}
    pruned = 0
    for stale in sorted((dest / "assets").rglob("*.png")):
        if stale.resolve() in kept:
            continue
        stale.unlink()
        pruned += 1
    return len(refs), copied, pruned


ITEM_ICON_GENERIC = "ICON_ITEMS"


def item_icon(repo, item_id):
    """The glyph the device draws for `item_id`, or None if it has no art.

    Mirrors itemIcon() (src/core/ui/items_screen.cpp): the naming convention and nothing
    else, so a None is a real gap in assets/, not a missing table row.
    """
    return asset_path(repo, f"ICON_ITEM_{item_id.upper()}")


def mod_icon(repo, mod_id):
    """The glyph the device would draw for `mod_id`, or None if it has no art.

    Mirrors mods_screen.cpp, which builds ICON_MOD_<UPPER ID> and draws nothing when that
    file is absent, so this is the CONVENTION, never a hand-kept map. A map here would go
    stale silently: a mod missing from it renders with the generic slot glyph in the bundle
    while shipping real art on the device, and nothing on either side would say so. A None
    is a real gap in assets/, the same as item_icon()'s.
    """
    return asset_path(repo, f"ICON_MOD_{mod_id.upper()}")


def move_icon(repo, move):
    """The glyph the device draws for a move row.

    Mirrors moveIcon() (src/core/ui/train_screen.cpp): the move's own art where it is
    drawn, else its line's glyph, else the glyph of its family.
    """
    line = move["line"] and asset_path(repo, f"ICON_LINE_{move['line'].upper()}")
    return (asset_path(repo, f"ICON_MOVE_{move['id'].upper()}") or line
            or asset_path(repo, f"ICON_MOVE_FAMILY_{move['family'].upper()}"))


# No MOD_TIERS / sector map here on purpose: a mod's tier IS a ladder position, and the
# ladder is the firmware's to state (areas/area_defs.h, published through the dump's
# "areas"). A copy kept here would read correctly right up until an area was inserted or
# reordered, then quietly label every mod with the wrong area: with nothing on either
# side to notice.
CONTEXT_USE = {"LockoutOnly": "LOCKOUT ONLY", "PreEncounter": "PRE-ENCOUNTER"}

def build_ladder_names(content):
    """Tier -> the area(s) that hand out that rank, straight off the published ladder.

    The deepest rung shares its rank with the DeepWeb Dive (one past the ladder, no
    AreaDef of its own), so that entry names both, which is what the site shows for an
    endgame mod that can come from either.
    """
    areas = content["areas"]
    names = {a["tier"]: a["name"].title() for a in areas}
    if areas:
        deepest = max(names)
        names[deepest] = names[deepest] + " / DeepWeb Dive"
    return names

def load_content(tool):
    """Run the compiled dump tool and return its JSON (the firmware's own view)."""
    if not Path(tool).exists():
        sys.exit(f"error: {tool} not found. Build it first:\n"
                 f"  make pedia   (or see the compile line in the repo-root Makefile)")
    out = subprocess.run([str(tool)], capture_output=True, text=True, check=True).stdout
    return json.loads(out)


def build_creatures(repo, content, warnings):
    """One entry per creature row: its place in the line, its successors, its sheet."""
    creatures = []
    for c in content["creatures"]:
        stnum, stname = STAGE.get(c["stage"], (0, c["stage"]))
        hint, context = c["hint"], c["context"]
        if not hint:
            warnings.append(f"creature '{c['id']}' has no hint field; add one to its creatures/<line>/line.h row")
            hint, context = "TODO: add a hint to this creature's row.", context or "TODO"
        # A branch node names a Good AND a Bad successor; a linear hop names one.
        linear, good, bad = c["evolvesToId"], c["evolvesToGoodId"], c["evolvesToBadId"]
        entry = {
            "id": c["id"], "name": c["name"], "stage": stnum, "stageName": stname,
            "line": c["line"],
            "evolvesTo": [x for x in ([linear] if linear else [good, bad]) if x],
            "hint": hint, "context": context,
        }
        entry.update(sprite_geometry(repo, c["sprite"], warnings))
        if good and bad:
            entry["branchSplit"] = True
        creatures.append(entry)
    return creatures


def build_lines(repo, content, creatures, warnings):
    """-> (line id -> display name, line id -> icon path).

    kEggLines names the lines you can HATCH into, which is not every line the
    roster has: the Trojan family is reached by cross-line divert and has no egg,
    so a line-keyed site section built from eggs alone would drop its creatures
    entirely. Seed from the egg table (it owns the display names), then add any
    line a creature row claims. An icon is emitted only where the art exists.
    """
    lines = {e["id"]: e["name"] for e in content["eggLines"]}
    for c in creatures:
        if c["line"] and c["line"] not in lines:
            lines[c["line"]] = c["line"].capitalize()
    line_icons = {}
    for lid in lines:
        name = f"ICON_LINE_{lid.upper()}"
        icon = asset_path(repo, name)
        if icon:
            line_icons[lid] = icon
        else:
            warnings.append(f"line '{lid}' has no {name}, so its section renders text-only")
    return lines, line_icons


def build_items(repo, content, warnings):
    """One entry per item.

    `effect` and `stats` arrive already rendered by the firmware's own expander, so
    the site shows the exact two strings the device's ITEMS detail screen draws.
    """
    items = []
    for d in content["items"]:
        icon = item_icon(repo, d["id"])
        it = {"id": d["id"], "name": d["name"], "type": d["type"], "rarity": d["rarity"],
              "effect": d["effect"], "stats": d["stats"],
              "icon": icon or asset_path(repo, ITEM_ICON_GENERIC)}
        if icon is None:
            warnings.append(f"item '{d['id']}' has no glyph in assets/; using generic ICON_ITEMS")
        if d["context"] in CONTEXT_USE:
            it["use"] = CONTEXT_USE[d["context"]]
        if d["use"] == "DecryptEgg":
            it["use"] = "EGG PHASE"
        if d["bits"]:
            it["bits"] = d["bits"]
        items.append(it)
    return items


def build_mods(repo, content):
    """One entry per mod, `iconFallback` marking one whose own glyph is not drawn."""
    mods = []
    for d in content["mods"]:
        m = {"id": d["id"], "name": d["name"], "tag": d["tag"], "rarity": d["rarity"],
             "tier": d["tier"], "equipLevel": d["equipLevel"],
             "effect": d["effect"], "stats": d["stats"],
             "icon": mod_icon(repo, d["id"]) or asset_path(repo, "ICON_MODS_SLOT")}
        if not mod_icon(repo, d["id"]):
            m["iconFallback"] = True
        if d["oneShot"]:
            m["oneShot"] = True
        if d["line"]:
            m["line"] = d["line"]
        if d["requiresLine"]:
            m["requiresLine"] = d["requiresLine"]
        mods.append(m)
    return mods


def build_move_groups(lines):
    """Group key -> heading, in the order the site lists them: every line gets its own."""
    return {"core": "CORE MOVES",
            **{lid: f"{name.upper()} LINE" for lid, name in lines.items()},
            "threat": "THREAT SIGNATURES"}


def build_moves(repo, content):
    """One entry per move, filed under the group the site lists it in."""
    moves = []
    for d in content["moves"]:
        group = "threat" if d["threat"] else (d["line"] or "core")
        mv = {"id": d["id"], "name": d["name"], "kind": d["kind"], "power": d["power"],
              "turns": d["turns"], "minStage": STAGE.get(d["minStage"], (0, d["minStage"]))[1],
              "desc": d["effect"], "stats": d["stats"], "group": group,
              "icon": move_icon(repo, d)}
        if d["id"] == "quick_jab":
            mv["innate"] = True
        moves.append(mv)
    return moves


def build_recipes(content, items, warnings):
    """The MERGE HUB table.

    Ids only, exactly as the dump publishes them: an ingredient id IS an item id, so
    the site joins each one onto the item row it already has rather than carrying a
    second copy of every dish name. A row whose output isn't in the item table is a
    real break (the dish would render nameless), so it warns rather than passing
    through quietly.
    """
    item_ids = {d["id"] for d in items}
    recipes = []
    for r in content["recipes"]:
        if r["output"] not in item_ids:
            warnings.append(f"recipe '{r['name']}' outputs '{r['output']}', "
                            "which is not an item, so it will render nameless")
        for inp in r["inputs"]:
            if inp["id"] not in item_ids:
                warnings.append(f"recipe '{r['name']}' wants ingredient '{inp['id']}', "
                                "which is not an item")
        recipes.append({"name": r["name"], "output": r["output"],
                        "outputQty": r["outputQty"], "inputs": r["inputs"],
                        "requires": r["requires"]})
    return recipes


def build_malbeasts(repo, content, warnings):
    """One entry per wild, labelled with the first zone that fields it "and deeper"."""
    beasts = []
    for b in content["malbeasts"]:
        zones = b["zones"]
        if not zones:
            warnings.append(f"wild '{b['id']}' is on the roster but no zone fields it")
        beast = {"id": b["id"], "name": b["name"], "tier": b["tier"],
                 "sector": (zones[0] if zones else "?")
                           + (" and deeper" if len(zones) > 1 else ""),
                 "hp": b["hp"], "speed": b["speed"], "moves": b["moves"]}
        beast.update(sprite_geometry(repo, b["sprite"], warnings))
        beasts.append(beast)
    return beasts


def build_achievements(repo, content, warnings):
    """One entry per achievement.

    Straight through from the firmware's own table (content_achievements.cpp), trigger
    prose already expanded by the device's own expander, so adding an achievement is a
    C++ row and nothing here. `hidden` rows keep their masked trigger text.
    """
    achievements = []
    for a in content["achievements"]:
        icon = asset_path(repo, a["icon"])
        if not icon:
            warnings.append(f"achievement '{a['key']}' names icon '{a['icon']}', "
                            "which no PNG under assets/ provides")
        row = {"key": a["key"], "name": a["name"], "trigger": a["trigger"],
               "icon": icon}
        if a.get("goal"):
            row["goal"] = a["goal"]
        if a.get("hidden"):
            row["hidden"] = True
        achievements.append(row)
    return achievements


def build_data(repo, content, warnings):
    """The whole published object, section by section, in the order the file carries them."""
    creatures = build_creatures(repo, content, warnings)
    lines, line_icons = build_lines(repo, content, creatures, warnings)
    items = build_items(repo, content, warnings)
    return {
        "meta": {"generated_from": "tools/dump_content.cpp", "site_version": "v1",
                 "lines": lines, "lineIcons": line_icons,
                 # Care mistakes a pet may carry into a split and still take each branch.
                 "careGoodMax": content["care"]["goodMax"],
                 "careBadMax": content["care"]["badMax"],
                 # The padlock every not-yet-unlocked row draws instead of its own
                 # glyph. Published rather than composed in web/app.js, so where the
                 # PNG lives stays one fact (asset_path) and sync_assets sees it as a
                 # reference, otherwise the bundle only carries it by the accident
                 # of some achievement row happening to use the same glyph.
                 "lockIcon": asset_path(repo, "ICON_LOCK")},
        "creatures": creatures,
        "malbeasts": build_malbeasts(repo, content, warnings),
        "items": items,
        "recipes": build_recipes(content, items, warnings),
        "mods": build_mods(repo, content),
        "modTiers": {str(k): v for k, v in build_ladder_names(content).items()},
        "moves": build_moves(repo, content),
        "moveGroups": build_move_groups(lines),
        "achievements": build_achievements(repo, content, warnings),
    }


def write_data(data, out):
    out.parent.mkdir(parents=True, exist_ok=True)
    out.write_text(
        "// pedia_data.js (GENERATED by tools/gen_pedia_data.py): DO NOT hand-edit.\n"
        "window.PEDIA_DATA = " + json.dumps(data, indent=2, ensure_ascii=False) + ";\n",
        encoding="utf-8")
    counted = ("creatures", "malbeasts", "items", "recipes", "mods", "moves")
    print(f"wrote {out}  (" + ", ".join(f"{len(data[k])} {k}" for k in counted) + ")")


def main():
    ap = argparse.ArgumentParser()
    ap.add_argument("--repo", default=".", type=Path)
    ap.add_argument("--out", default="web/data/pedia_data.js", type=Path)
    ap.add_argument("--bundle", default="web", type=Path,
                    help="served bundle root that referenced assets are copied into")
    ap.add_argument("--no-sync-assets", dest="sync_assets", action="store_false",
                    help="write the data file only, leaving the bundle's assets alone")
    ap.add_argument("--dump-content", default="build/dump_content", type=Path,
                    help="the compiled tools/dump_content.cpp that publishes the tables")
    args = ap.parse_args()

    warnings = []
    data = build_data(args.repo, load_content(args.dump_content), warnings)
    write_data(data, args.out)

    if args.sync_assets:
        total, copied, pruned = sync_assets(args.repo, data, args.bundle, warnings)
        print(f"synced {args.bundle}/assets  ({total} referenced, {copied} updated, "
              f"{pruned} pruned)")

    for w in warnings:
        print("  WARN:", w, file=sys.stderr)


if __name__ == "__main__":
    main()
