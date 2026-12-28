#!/usr/bin/env python3
"""
gen_assets.py:  Malwarium build-time asset + palette codegen.

Converts the shippable PNGs in assets/ into C++ sprite arrays, and PAL_CORE.json
into a role-token palette table, written to src/generated/. A sheet is stored in
whichever of SpriteData's four forms is smallest (core/render/sprite.h): a 1-bit mask,
a deduplicated tile grid over a derived palette, flat `bpp`-bit indices into one, or
full RGB565 + alpha.

Design notes
------------
* Pure standard library (zlib only): no Pillow / external deps, so any team
  member can regenerate assets with a stock Python 3. All shippable PNGs are
  8-bit RGBA, non-interlaced, filter-method 0 (verified), which keeps the
  decoder lean.
* Underscore-prefixed files (assets/_*.png) are design studies and are skipped.
* Pet sprite sheets (SPR_PET_*) are horizontal strips of 56x48 logical frames;
  everything else is treated as a single frame. A pet sheet whose height is a
  clean multiple of 48 is a vertical stack of that many ROWS (each its own
  56xN-frame strip) rather than one tall frame: see PET_ROW_H below.

Run from the repo root:  python3 tools/gen_assets.py
`--palettes` prints what each sheet's derived palette holds instead of generating, which
is the survey behind a tools/snap_palette.py pass.
"""

import os
import re
import sys
import json

sys.path.insert(0, os.path.dirname(os.path.abspath(__file__)))
from png_io import decode_png_rgba  # noqa: E402

REPO = os.path.dirname(os.path.dirname(os.path.abspath(__file__)))
ASSETS_DIR = os.path.join(REPO, "assets")
OUT_DIR = os.path.join(REPO, "src", "generated")


def asset_paths(repo=None):
    """The atlas: every compiled asset's name -> its repo-relative PNG path.

    assets/ IS the atlas: every PNG under it is RGB565 data linked into the
    firmware whether or not a line of code names it, so the tree listing and the
    shipped set are the same thing. Art with no consumer belongs in assets/_attic/
    instead; any path part starting with `_` is skipped, which covers both the attic
    and a design study parked loose at the top level.

    The subfolders (sprites/ · icons/ · ui/) are for readers only: an asset's id is
    its BASENAME, so art can be refiled without renaming anything downstream. The
    cost of that is that two PNGs sharing a basename would be two files claiming one
    id, which raises here rather than silently resolving to whichever sorted last.

    This is the one place that knows where an asset lives: every other tool asks it
    instead of globbing. gen_pedia_data.py asks about its own `--repo`, hence the override.
    """
    repo = REPO if repo is None else os.path.abspath(repo)
    found = {}
    for root, dirs, files in os.walk(os.path.join(repo, "assets")):
        dirs[:] = sorted(d for d in dirs if not d.startswith((".", "_")))
        for fn in sorted(files):
            if not fn.endswith(".png") or fn.startswith("_"):
                continue
            name = fn[: -len(".png")]
            rel = os.path.relpath(os.path.join(root, fn), repo).replace(os.sep, "/")
            if name in found:
                raise ValueError(
                    f"{name}: two PNGs claim this name ({found[name]} and {rel}). "
                    "An asset id is its basename, so basenames must be unique "
                    "across all of assets/.")
            found[name] = rel
    return dict(sorted(found.items()))


PET_FRAME_W = 56          # spec: pet sprite cell is 56x48 logical
PET_ROW_H = 48            # a pet sheet's height, if a clean multiple of this, is that many rows
PET_PREFIX = "SPR_PET_"
# The families whose every sheet is the idle over the attack (tools/gen_malbeast_art.py), on
# whatever cell the drawing needs: 48 or 56 tall for a wild, taller still for an area boss.
TWO_POSE_PREFIXES = ("SPR_MALBEAST_", "SPR_BOSS_")

# Which way the DRAWING in a sheet is turned (SpriteData::facing, core/render/sprite.h).
# An authorial fact about the art, so it is declared here rather than measured: no pass
# over pixels can tell a head from a tail.
#
# ONLY the sheets with a side to them appear. Everything absent is Facing::None and is
# never mirrored, which is right for the three-quarter turned-to-the-viewer standing
# pose assets/CREATURE_VISUAL_RULES.md §2 asks every creature for (Paypup, Malbear,
# Pingcub, the whole Metamorphic octopus branch), for every egg and stand-in, and for
# all of the icon/UI family. The Worm replica glyphs are absent deliberately: 16x8 of
# 1-bit outline is below the size at which a facing reads at all, and the rank they
# stand in is already seated toward the enemy by the caller (ui/worm_replicas.h).
#
# Add a row when a new sheet's body reads across its cell. Getting one wrong turns a
# creature away from its opponent. Check each row against its own sheet.
FACING = {
    # Head to the right of the cell.
    "SPR_PET_BAITRACUDA": "Right",
    "SPR_PET_BREECHEETAH": "Right",
    "SPR_PET_CLICKBAIT": "Right",
    "SPR_PET_CROAKEN": "Right",
    "SPR_PET_GOLIAUTH": "Right",
    "SPR_PET_PWNTHER": "Right",
    "SPR_PET_SPAMWHALE": "Right",
    "SPR_PET_GENERIC_DAEMON": "Right",
    # The whole Worm line, drawn head-to-upper-right by tools/gen_worm_art.py: the one
    # family that is mechanically consistent, because a tool draws it.
    "SPR_PET_NODEATODE": "Right",
    "SPR_PET_ROOTGRUB": "Right",
    "SPR_PET_SHENLOOP": "Right",
    "SPR_PET_THREADBORE": "Right",
    "SPR_PET_USBASILISK": "Right",
    "SPR_PET_COAXEEL": "Right",

    # The strike marks, every one drawn as though the blow travels right; the screen
    # mirrors them for a blow going the other way.
    "UI_STRIKE_COMMON": "Right",
    "UI_STRIKE_RANSOMWARE": "Right",
    "UI_STRIKE_PHISHING": "Right",
    "UI_STRIKE_TROJAN": "Right",
    "UI_STRIKE_WORM": "Right",

    # Head to the left of the cell.
    "SPR_PET_BARKMAIL": "Left",
    "SPR_PET_CUTTLEFORK": "Left",
    "SPR_PET_EXTORGI": "Left",
    "SPR_PET_KALICO": "Left",
    "SPR_PET_KEYLOGGERHEAD": "Left",
    "SPR_PET_LEATHERBACKDOOR": "Left",
    "SPR_PET_PHISHLET": "Left",
    "SPR_PET_TADPOLL": "Left",
    "SPR_PET_WIRE_HEIR": "Left",
    "SPR_PET_GENERIC_SCRIPT": "Left",
    # Every wild malbeast with a side to it faces left, and a wild always holds the
    # right-hand seat, so the line already looks into the fight and mirrors nowhere.
    "SPR_MALBEAST_BUFFER_WYRM": "Left",
    "SPR_MALBEAST_CACHE_GHOUL": "Left",
    "SPR_MALBEAST_GLITCHHOG": "Left",
    "SPR_MALBEAST_KERNEL_LEVIATHAN": "Left",
    "SPR_MALBEAST_BLOATFISH": "Left",
    "SPR_MALBEAST_HOAXOLOTL": "Left",
    "SPR_MALBEAST_FUZZARD": "Left",
    "SPR_MALBEAST_GATORWAY": "Left",
    "SPR_MALBEAST_TERMINITE": "Left",
    "SPR_MALBEAST_NULLTILUS": "Left",
    "SPR_MALBEAST_DANGLERFISH": "Left",
    "SPR_MALBEAST_MEMORAY": "Left",
    "SPR_MALBEAST_COBOLACANTH": "Left",
    "SPR_MALBEAST_HIJACKAL": "Left",
    "SPR_MALBEAST_SCORPWNION": "Left",
    "SPR_MALBEAST_CENTIPEER": "Left",
    "SPR_MALBEAST_LANCER": "Left",
    "SPR_MALBEAST_PROWLER": "Left",
    "SPR_MALBEAST_TITAN": "Left",
    "SPR_MALBEAST_REAPER": "Left",
    # The bosses drawn side-on, for the same reason: a boss holds the right-hand seat too.
    "SPR_BOSS_TURING": "Left",
    "SPR_BOSS_SHARMAN": "Left",
    "SPR_BOSS_TONELOC": "Left",
    "SPR_BOSS_BARON_BONZI": "Left",
    "SPR_BOSS_MIRAI": "Left",
    "SPR_BOSS_NIMDA": "Left",
    "SPR_BOSS_MORRIS_THE_WYRM": "Left",
    "SPR_BOSS_SUPERFISH": "Left",
    "SPR_BOSS_ZLOB_CONGER": "Left",
    "SPR_BOSS_GREEN_BUTTON": "Left",
    "SPR_BOSS_SUPRNOVA_SERPENT": "Left",
    "SPR_BOSS_SUNKEN_SEVENTH": "Left",
    "SPR_BOSS_CAPN_CRACKER": "Left",
}

# The sheets whose cell the defaults in frame_width() and frame_rows() would get wrong:
# asset name -> (one frame's width, one row's height). A strip that is not a creature
# reads as one wide frame without its row here, and an oversized creature as one huge cell.
CELLS = {
    "SPR_EGG_PHISH_MICRO": (14, 14),   # the clutch tile's swim loop
    "ICON_EXPL": (28, 28),             # the globe's rotation
    # The battery shell at five fill levels, empty to four bars. Not an animation: the
    # engine picks the frame from the reading (core/device/power_status.h).
    "ICON_SYS_BATTERY": (16, 16),
    # The Worm replicas, in idle/attack/death pairs: one glyph the whole line shares.
    "SPR_WORM_REPLICA_ATTACK": (16, 8),
    "SPR_WORM_REPLICA_DEFEND": (16, 8),
    # A Trojan disguise prop's rest, lean, lean, eyes and blink, shared by the whole line
    # (core/model/idle_disguise.h).
    "SPR_DISGUISE_FILE": (24, 24),
    "SPR_DISGUISE_FLOPPY": (24, 24),
    "SPR_DISGUISE_USB": (24, 24),
    "SPR_DISGUISE_MONITOR": (24, 24),
    "SPR_DISGUISE_MALWARIUM": (24, 24),
    # The Phishing mail, level and tipped each way (core/model/idle_feeding.h).
    "SPR_MAIL_ENVELOPE": (14, 12),
    "SPR_MAIL_ADDRESS": (14, 12),
    "SPR_MAIL_PASSWORD": (14, 12),
    "SPR_LURE_CURSOR": (12, 16),
    # The pet's gestures (core/ui/emote.h): one glyph a sheet, each frame a pose of it.
    "SPR_EMOTE_EXCLAIM": (8, 16),
    "SPR_EMOTE_QUESTION": (10, 14),
    "SPR_EMOTE_SQUIGGLE": (6, 12),
    "SPR_EMOTE_HEART": (10, 10),
    "SPR_EMOTE_VEIN": (14, 14),
    "SPR_EMOTE_SPARKLE": (10, 10),
    # The combat screen's strike marks: the pair a source alternates between
    # (tools/gen_fight_art.py).
    "UI_STRIKE_COMMON": (28, 44),
    "UI_STRIKE_RANSOMWARE": (28, 44),
    "UI_STRIKE_PHISHING": (28, 44),
    "UI_STRIKE_TROJAN": (28, 44),
    "UI_STRIKE_WORM": (28, 44),
    # The two fight-status glyphs that move: a skull that rocks, a pair of stars going
    # round. The rest of the ICON_FIGHT_* family is a single 8x8 cell.
    "ICON_FIGHT_DOT": (8, 8),
    "ICON_FIGHT_STUN": (8, 8),
    # The training dummy, its idle over its forward lean as a wild malbeast's are.
    "SPR_DUMMY": (56, 48),
    # The croak rears the frog up past the 48 rows a Script cell has.
    "SPR_PET_CROAKEN": (56, 56),
    # The Daemons, whose cell is sized to the creature and never the creature trimmed to
    # the cell: 64 tall, and as wide as the widest pose (an arm thrown clear of the body,
    # a gallop at full stretch).
    "SPR_PET_WIRE_HEIR": (96, 64),
    "SPR_PET_TENTACLONE": (72, 64),
    "SPR_PET_MORPHOPUS": (100, 64),
    "SPR_PET_SYNCAELIA": (78, 64),
    "SPR_PET_BREECHEETAH": (104, 64),
    "SPR_PET_SPAMWHALE": (96, 64),
    "SPR_PET_GOLIAUTH": (96, 64),
    "SPR_PET_LEATHERBACKDOOR": (96, 64),
    "SPR_PET_BAITRACUDA": (96, 64),
}


# ---------------------------------------------------------------------------
#  Colour helpers
# ---------------------------------------------------------------------------
def rgb565(r, g, b):
    return ((r >> 3) << 11) | ((g >> 2) << 5) | (b >> 3)


def luminance(r, g, b):
    """Perceptual luminance 0..1 (Rec.709 on sRGB 8-bit, simple form)."""
    return (0.2126 * r + 0.7152 * g + 0.0722 * b) / 255.0


def hex_to_rgb(h):
    h = h.lstrip("#")
    return int(h[0:2], 16), int(h[2:4], 16), int(h[4:6], 16)


def ident(name):
    return re.sub(r"[^0-9a-zA-Z]", "_", name).upper()


# ---------------------------------------------------------------------------
#  Sprite generation
# ---------------------------------------------------------------------------
def frame_width(name, img_w):
    if name in CELLS:
        return CELLS[name][0]
    # A creature sheet is a strip of 56px frames. One whose width is not whole frames is a
    # single oversized cell (Cryptoad, the generic Daemon), and so is everything that is not
    # a creature: BG_EGG_CLUTCH is wider than tall and still one panel.
    if name.startswith(PET_PREFIX) and img_w % PET_FRAME_W == 0:
        return PET_FRAME_W
    return img_w


def frame_rows(name, img_h):
    # Rows are clips, and which row plays which is the creature's own content row
    # (CreatureDef::clips, core/content/creature_defs.h).
    if name in CELLS:
        row_h = CELLS[name][1]
        # Checked rather than floor-divided: a dropped last row is invisible, since only
        # the clip that names it draws nothing.
        if img_h % row_h:
            raise SystemExit(f"{name}: height {img_h} is not whole rows of {row_h} (CELLS)")
        return img_h // row_h
    if name.startswith(TWO_POSE_PREFIXES):
        if img_h % 2:
            raise SystemExit(f"{name}: height {img_h} is not two rows (idle, attack)")
        return 2
    if name.startswith(PET_PREFIX) and img_h % PET_ROW_H == 0:
        return img_h // PET_ROW_H
    return 1


def facing(name):
    # The C++ enumerator for this sheet's declared facing; unlisted is the never-mirrored
    # default. See FACING above.
    return "Facing::" + FACING.get(name, "None")


class Sheet:
    """One PNG as the emitters need it: its frame grid, its pixels, and its symbol.

    `cx0`/`cx1` are the drawn band inside a frame cell, folded across every frame and row
    (SpriteData::contentX0/contentX1): measured here because it is a fact about the art and
    nothing at runtime should be re-deriving it. A fully transparent sheet keeps the whole
    frame, which is what the reader's fallback answers anyway.
    """

    def __init__(self, name, path):
        self.name, self.sym = name, "ASSET_" + ident(name)
        self.w, self.h, rgba = decode_png_rgba(path)
        self.fw, self.rows = frame_width(name, self.w), frame_rows(name, self.h)
        if self.w % self.fw != 0:
            raise ValueError(f"{name}: width {self.w} not a multiple of frame {self.fw}")
        if self.h % self.rows != 0:
            raise ValueError(f"{name}: height {self.h} not a multiple of {self.rows} rows")
        self.frames, self.cell_h = self.w // self.fw, self.h // self.rows
        self.a = list(rgba[3::4])
        self.rgb = [rgb565(*rgba[i:i + 3]) for i in range(0, len(rgba), 4)]
        drawn = {i % self.w % self.fw for i, a in enumerate(self.a) if a}
        self.cx0, self.cx1 = (min(drawn), max(drawn) + 1) if drawn else (0, self.fw)

    def definition(self, pixels):
        """The SpriteData initialiser: the shared geometry, then `pixels`, the storage form's
        own trailing fields."""
        return (f"const SpriteData {self.sym} = {{ {self.w}, {self.cell_h}, {self.fw}, "
                f"{self.frames}, {self.rows}, {self.cx0}, {self.cx1}, {facing(self.name)}, "
                f"{pixels} }};\n")


def c_array(ctype, name, values):
    return f"static const {ctype} {name}[] = {{{', '.join(str(v) for v in values)}}};\n"


def emit_sheet(sheet):
    """The sheet's C++ definition, in whichever storage form spends the fewest bytes."""
    ink = mask_ink(sheet.rgb, sheet.a)
    if ink is not None:
        return _emit_mask(sheet, ink)
    pal = sheet_palette(sheet.rgb, sheet.a)
    if pal is None:
        return _emit_sprite(sheet)
    # Both palette forms cost the same pixels; take whichever stores them smaller.
    idx = pixel_indices(sheet.rgb, sheet.a, pal)
    tiled = best_tiling(sheet.w, sheet.h, idx, len(pal))
    if tiled and tiled[0] < row_bytes(sheet.w, index_bpp(len(pal))) * sheet.h:
        return _emit_tiled(sheet, pal, tiled)
    return _emit_indexed(sheet, pal, idx)


def gen_sprites():
    """-> (declarations, definitions, table rows), one of each per sheet asset_paths() finds.

    One flat namespace, which includes the SPR_PET_GENERIC_* stage stand-ins: a creature
    whose final art isn't drawn yet is wired to one of those, so content never waits on art.
    """
    paths = asset_paths()
    # A key that names nothing is a typo whose own sheet falls back to the default: turned
    # away from its opponent, or cut as one wide frame.
    unknown = sorted((set(FACING) | set(CELLS)) - set(paths))
    if unknown:
        raise ValueError("FACING or CELLS names assets that do not exist: "
                         + ", ".join(unknown))
    decls, defs, table = [], [], []
    for name, rel in paths.items():
        s = Sheet(name, os.path.join(REPO, rel))
        decls.append(f"extern const SpriteData {s.sym};")
        defs.append(emit_sheet(s))
        table.append((name, s.sym, s.w, s.h, s.fw, s.frames, s.rows))
    return decls, defs, table


def mask_ink(rgb_vals, a_vals):
    """The one colour this image is drawn in, or None if it needs full storage.

    An image qualifies as a 1-bit mask when it carries no information a bitmap would
    lose: every pixel is fully transparent or fully opaque, and every opaque pixel is
    the same colour. Most of the ICON_*/UI_* family is exactly that: a flat fill on
    transparent, because dim/bright is engine brightness and the colour is applied at
    draw time, so it spends RGB565 + alpha, 24 bits per pixel, to carry one.

    Detected rather than keyed off the name, so the emitted pixels are identical either
    way and an icon that ever gains a gradient silently falls back to full storage
    instead of being quietly flattened.
    """
    ink = None
    for rgb, a in zip(rgb_vals, a_vals):
        if a == 0:
            continue
        if a != 255:
            return None                  # a soft edge is real information
        if ink is None:
            ink = rgb
        elif rgb != ink:
            return None                  # more than one colour
    return ink                           # None for a fully transparent image: no ink


def pixel_counts(rgb_vals, a_vals):
    """How many pixels wear each distinct (colour, coverage) pair. Every fully transparent
    pixel is one pair whatever the RGB under it, so a sheet's background never widens its
    palette."""
    counts = {}
    for rgb, a in zip(rgb_vals, a_vals):
        key = (0, 0) if a == 0 else (rgb, a)
        counts[key] = counts.get(key, 0) + 1
    return counts


def sheet_palette(rgb_vals, a_vals):
    """This sheet's distinct (colour, coverage) pairs, most-used first, or None.

    The palette is DERIVED, never declared: whatever pairs the pixels actually hold are
    the palette, so a repainted or extended sheet needs no table kept in step with it and
    a new colour costs one more entry, and, only when the count crosses a power of two,
    one more bit per pixel. Ordering by frequency is what makes that cheap to look at: the
    tail of a creature's palette is where stray anti-aliasing and off-model pixels collect,
    and `--palettes` prints it.

    None means more than 256 entries: an image an 8-bit index cannot address, which keeps
    full storage.
    """
    counts = pixel_counts(rgb_vals, a_vals)
    if len(counts) > 256:
        return None
    return [k for k, _ in sorted(counts.items(), key=lambda kv: (-kv[1], kv[0]))]


def index_bpp(n):
    """Bits needed to address `n` palette entries."""
    b = 1
    while (1 << b) < n:
        b += 1
    return b


def pixel_indices(rgb_vals, a_vals, pal):
    """The sheet as palette indices, row-major: what both palette forms actually store."""
    lut = {key: i for i, key in enumerate(pal)}
    return [lut[(0, 0) if a == 0 else (rgb, a)]
            for rgb, a in zip(rgb_vals, a_vals)]


def pack_bits(values, width, count):
    """`count` fields of `width` bits, MSB first, packed into whole bytes."""
    out = bytearray(row_bytes(count, width))
    for i, v in enumerate(values):
        base = i * width
        for k in range(width):
            if v & (1 << (width - 1 - k)):
                out[(base + k) >> 3] |= 0x80 >> ((base + k) & 7)
    return out


def build_tiling(w, h, idx, edge):
    """-> (blob, tmap) for a grid of `edge`-square tiles, identical tiles stored once.

    A tile's first byte is the width IT needs, which is what lets the empty margin around
    a drawing (one palette entry all through) cost a byte however large it is. `tmap`
    holds byte offsets rather than tile ids, so two positions sharing pixels share an
    offset and there is no second table to walk.
    """
    cols, rows_ = (w + edge - 1) // edge, (h + edge - 1) // edge
    blob, tmap, seen = bytearray(), [], {}
    for ty in range(rows_):
        for tx in range(cols):
            cell = tuple(idx[y * w + x] if (x < w and y < h) else 0
                         for y in range(ty * edge, ty * edge + edge)
                         for x in range(tx * edge, tx * edge + edge))
            at = seen.get(cell)
            if at is None:
                at = seen[cell] = len(blob)
                tb = index_bpp(max(cell) + 1) if max(cell) else 0
                blob.append(tb)
                if tb:
                    blob += pack_bits(cell, tb, edge * edge)
            tmap.append(at)
    blob.append(0)                       # pad: spriteTileIndexAt reads a two-byte window
    return blob, tmap


def best_tiling(w, h, idx, entries):
    """-> (pixel bytes, edge, blob, tmap) for the cheapest tile size, or None.

    Tile size is a real per-sheet choice rather than one constant: resampled art with
    little repetition prefers a 4px tile, where the grid is fine enough to still find
    matches, while cleanly drawn animation prefers 8px, where each match is worth more.
    """
    best = None
    for edge in (4, 8, 16):
        blob, tmap = build_tiling(w, h, idx, edge)
        if len(blob) > 0xFFFF:           # a tmap entry is a uint16 byte offset
            continue
        cost = len(blob) + len(tmap) * 2
        if best is None or cost < best[0]:
            best = (cost, edge, blob, tmap)
    return best


def row_bytes(w, bpp):
    """One row of `w` `bpp`-bit pixels, padded to a whole byte so every row starts on one
    and the reader's index math needs no carry between rows."""
    return (w * bpp + 7) // 8


def _emit_sprite(sheet):
    """Full storage: RGB565 beside 8-bit alpha."""
    sym = sheet.sym
    return (c_array("uint16_t", f"{sym}_rgb", (f"0x{v:04x}" for v in sheet.rgb))
            + c_array("uint8_t", f"{sym}_a", sheet.a)
            + sheet.definition(f"{sym}_rgb, {sym}_a"))


def _emit_mask(sheet, ink):
    """Pack the alpha plane as 1bpp: row-major, MSB first, each row padded to a byte.
    spriteAlphaAt in core/render/sprite.h is the only thing that unpacks this."""
    stride = row_bytes(sheet.w, 1)
    packed = bytearray(stride * sheet.h)
    for i, a in enumerate(sheet.a):
        if a:
            y, x = divmod(i, sheet.w)
            packed[y * stride + (x >> 3)] |= 0x80 >> (x & 7)
    sym = sheet.sym
    return (c_array("uint8_t", f"{sym}_bits", packed)
            + sheet.definition(f"nullptr, nullptr, {sym}_bits, 0x{ink:04x}"))


def _palette_arrays(sym, pal):
    return (c_array("uint16_t", f"{sym}_pal", (f"0x{c:04x}" for c, _ in pal))
            + c_array("uint8_t", f"{sym}_palA", (a for _, a in pal)))


def _emit_indexed(sheet, pal, idx):
    """Pack the sheet as `bpp`-bit palette indices, row-major, MSB first, each row padded
    to a byte.

    Within a row an index may straddle a byte, which is why one pad byte follows the array:
    it is what makes the two-byte window spriteIndexAt reads in-bounds on the last pixel.
    """
    bpp, w = index_bpp(len(pal)), sheet.w
    packed = bytearray()
    for y in range(sheet.h):
        packed += pack_bits(idx[y * w:(y + 1) * w], bpp, w)
    packed.append(0)
    sym = sheet.sym
    return (c_array("uint8_t", f"{sym}_bits", packed) + _palette_arrays(sym, pal)
            + sheet.definition(f"nullptr, nullptr, {sym}_bits, 0, "
                               f"{sym}_pal, {sym}_palA, {bpp}"))


def _emit_tiled(sheet, pal, tiled):
    """Emit the tile blob and the grid's offset map. See build_tiling for the layout."""
    _cost, edge, blob, tmap = tiled
    shift = edge.bit_length() - 1
    sym = sheet.sym
    return (c_array("uint8_t", f"{sym}_tiles", blob) + c_array("uint16_t", f"{sym}_tmap", tmap)
            + _palette_arrays(sym, pal)
            + sheet.definition(f"nullptr, nullptr, nullptr, 0, {sym}_pal, {sym}_palA, 0, "
                               f"{sym}_tiles, {sym}_tmap, {shift}"))


# ---------------------------------------------------------------------------
#  Palette generation (PAL_CORE.json -> role tokens)
# ---------------------------------------------------------------------------
def gen_palette():
    """-> (tokens, themes)

    tokens: [(token_name, base_hex)] in Pal-enum order, from the role groups.
    themes: [(theme_name, [hex per token])]. Index 0 is always the base set, so
    a build with no "themes" block still emits a valid one-theme table.

    A theme names only the tokens it CHANGES; everything else falls through to
    base. That keeps a variant honest about what it is actually restating, and
    means a new token added to the base groups doesn't silently go missing from
    every variant.
    """
    with open(os.path.join(ASSETS_DIR, "PAL_CORE.json")) as f:
        pal = json.load(f)
    tokens = []  # (token_name, hex)
    for group, entries in pal.items():
        if group in ("_meta", "themes"):
            continue
        for key, val in entries.items():
            if key.startswith("_"):
                continue
            tokens.append((key, val["hex"]))

    themes = [("base", [h for _, h in tokens])]
    known = {name for name, _ in tokens}
    for theme, overrides in pal.get("themes", {}).items():
        if theme.startswith("_"):
            continue
        unknown = [k for k in overrides if not k.startswith("_") and k not in known]
        if unknown:
            raise SystemExit(f"PAL_CORE theme '{theme}' overrides unknown tokens: {unknown}")
        themes.append((theme, [overrides.get(name, hexv) for name, hexv in tokens]))
    return tokens, themes


def emit_palette_header(tokens, themes):
    lines = [
        "// AUTO-GENERATED by tools/gen_assets.py. Do not edit.",
        "#pragma once",
        "#include <cstdint>",
        "",
        "namespace mal {",
        "",
        "// PAL_CORE role tokens. Bind every UI colour to one of these names, never to",
        "// a literal, so a theme can be swapped under the whole interface without",
        "// changing a drawing call.",
        "enum class Pal : uint8_t {",
    ]
    for name, _ in tokens:
        lines.append(f"    {ident(name)},")
    lines.append("    Count")
    lines.append("};")
    lines.append("")
    lines.append(f"constexpr int kPalThemeCount = {len(themes)};")
    lines.append("")
    lines.append("// Theme names, indexed as kPalRgb565's first subscript.")
    lines.append("inline const char* const kPalThemeNames[] = {")
    for name, _ in themes:
        lines.append(f'    "{name}",')
    lines.append("};")
    lines.append("")
    lines.append("// RGB565 per [theme][token]. Read it through palColor(), never directly:")
    lines.append("// that indirection is the theme switch.")
    lines.append("inline const uint16_t kPalRgb565[kPalThemeCount][static_cast<int>(Pal::Count)] = {")
    for theme, hexes in themes:
        lines.append(f"    {{  // {theme}")
        for (name, _), hexv in zip(tokens, hexes):
            r, g, b = hex_to_rgb(hexv)
            lines.append(f"        0x{rgb565(r, g, b):04x}, // {name} {hexv}")
        lines.append("    },")
    lines.append("};")
    lines.append("")
    lines.append("// Perceptual luminance 0..1 per [theme][token] (for the grayscale gate).")
    lines.append("inline const float kPalLum[kPalThemeCount][static_cast<int>(Pal::Count)] = {")
    for theme, hexes in themes:
        lines.append(f"    {{  // {theme}")
        for (name, _), hexv in zip(tokens, hexes):
            r, g, b = hex_to_rgb(hexv)
            lines.append(f"        {luminance(r, g, b):.4f}f, // {name}")
        lines.append("    },")
    lines.append("};")
    lines.append("")
    lines.append("} // namespace mal")
    lines.append("")
    return "\n".join(lines)


def emit_assets_header(decls, table):
    lines = [
        "// AUTO-GENERATED by tools/gen_assets.py. Do not edit.",
        "#pragma once",
        '#include "core/render/sprite.h"',
        "",
        "namespace mal {",
        "",
    ]
    lines += decls
    lines.append("")
    lines.append("// Resolve a sprite by its asset name (the AssetSource seam: an")
    lines.append("// SD-backed source resolves the same names against card art later).")
    lines.append("// Sorted by strcmp order: EmbeddedAssets::sprite binary-searches it.")
    lines.append("struct AssetEntry { const char* name; const SpriteData* data; };")
    lines.append("inline const AssetEntry kAssetTable[] = {")
    for name, sym, *_ in sorted(table, key=lambda t: t[0].encode()):
        lines.append(f'    {{"{name}", &{sym}}},')
    lines.append("};")
    lines.append(f"inline constexpr int kAssetCount = {len(table)};")
    lines.append("")
    lines.append("} // namespace mal")
    lines.append("")
    return "\n".join(lines)


def emit_assets_source(defs):
    lines = [
        "// AUTO-GENERATED by tools/gen_assets.py. Do not edit.",
        '#include "generated/assets.h"',
        "",
        "namespace mal {",
        "",
    ]
    lines += defs
    lines.append("} // namespace mal")
    lines.append("")
    return "\n".join(lines)


def report_palettes():
    """Print every sheet's derived palette, biggest first: the survey behind a fold.

    A sheet's cost is `ceil(log2(entries))` bits per pixel, so what matters is not the
    palette's size but which side of a power of two it sits on, and that is decided by a
    tail of one- and two-pixel entries rather than by the colours the art is drawn in.
    The `drift` column is how many entries are worn by fewer than 50 pixels: fold them
    and the sheet may drop a bit. tools/snap_palette.py is what does the folding.
    """
    for name, rel in sorted(asset_paths().items()):
        s = Sheet(name, os.path.join(REPO, rel))
        if mask_ink(s.rgb, s.a) is not None:
            continue                              # a mask has one colour and no tail
        counts = pixel_counts(s.rgb, s.a)
        n = len(counts)
        bpp = index_bpp(n) if n <= 256 else 24
        drift = sum(1 for c in counts.values() if c < 50)
        floor = index_bpp(max(1, n - drift)) if n <= 256 else 24
        print(f"{name:34} {s.w}x{s.h:<4} {n:4} entries  {bpp} bpp  "
              f"drift {drift:3}  -> {floor} bpp")
        for (c, a), cnt in sorted(counts.items(), key=lambda kv: -kv[1]):
            print(f"    0x{c:04x} a={a:<3} {cnt:6}")


def write_if_changed(name, text):
    """Write a generated file, leaving one that already says this alone: nearly every unit
    includes the palette or the atlas, so a new timestamp is a rebuild of the whole engine."""
    path = os.path.join(OUT_DIR, name)
    if os.path.exists(path):
        with open(path) as f:
            if f.read() == text:
                return
    with open(path, "w") as f:
        f.write(text)


def main():
    if "--palettes" in sys.argv[1:]:
        return report_palettes()
    os.makedirs(OUT_DIR, exist_ok=True)
    decls, defs, table = gen_sprites()
    tokens, themes = gen_palette()

    write_if_changed("pal_core.h", emit_palette_header(tokens, themes))
    write_if_changed("assets.h", emit_assets_header(decls, table))
    write_if_changed("assets.cpp", emit_assets_source(defs))

    print(f"gen_assets: {len(table)} sprites, {len(tokens)} palette tokens "
          f"x {len(themes)} theme(s) "
          f"-> {os.path.relpath(OUT_DIR, REPO)}/")
    for name, _sym, w, h, fw, frames, rows in table:
        if frames > 1 or rows > 1:
            rowdesc = f", {rows} rows" if rows > 1 else ""
            print(f"  {name}: {w}x{h}  ({frames} frames of {fw}x{h // rows}{rowdesc})")


if __name__ == "__main__":
    sys.exit(main())
