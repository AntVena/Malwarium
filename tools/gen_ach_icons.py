#!/usr/bin/env python3
"""
gen_ach_icons.py: the achievement board's 1-bit glyphs, and the grammar they share.

An AUTHORING step, not a build step, and it owns the PNGs it emits: the committed files
under assets/icons/ are what the web 'Pedia serves, and this is what they are
regenerated FROM. Sibling to gen_item_icons.py, same shape:

    python3 tools/gen_ach_icons.py                    # write every glyph
    python3 tools/gen_ach_icons.py --check            # committed art still matches?
    python3 tools/gen_ach_icons.py --preview DOCK_5   # ASCII one glyph to the terminal

Why a tool at all
-----------------
The 'Pedia draws achievements as a GRID, and a grid only reads if the rows share a
grammar. assets/ASSET_MANIFEST.md (§S, the Achievement icons row) states it: one bespoke glyph per row, no
reuse, and most rows are LADDERS: one motif plus a countable tally, so a reader sees
which rung a row is before they read anything. That is a rule about the SET, and
hand-drawing drifts away from it one file at a time.

So the grammar lives here as code rather than as a convention people remember:

  * 20x20, one ink, full alpha or none: pure white on transparent, tinted at draw
    time. No greys: they survive neither the tint nor the x1.75 upscale.
  * strokes are 2px, for the same reason the pantry's are: a 1px line disappears.
  * the MOTIF occupies rows 0..13. Rows 14..19 belong to the footer, and a motif that
    reaches into them is what makes a tally stop reading as a count.
  * the FOOTER is one of four, and it is what the row's own kind decides:
      tally(n)  a ladder rung: n marks, 2px wide, pitch 4, centred (start x = 11-2n);
                past five it wraps onto a second line (see tally)
      bar()     "all of them": a full-width rule under the motif
      chevron() "took one deep": a narrowing wedge
      shelf()   "all of them, alive, AT ONCE": the bar with two uprights
    The first three are measured off the shipped art (BOSS_FIRST..BOSS_100 for the
    tally, FULL_LINE_TROJAN for the bar, DEEP_LINE_TROJAN for the chevron), so a glyph
    made here lands in the same grid as one drawn before this file existed. The fourth
    is built ON the bar for the same reason: the ARCH collection rows say the same
    "every one of them" the bar does, plus the part the bar cannot: that they were all
    on the rack together, so it is that rule inside a bracket, not a new shape.

A MOTIF is authored as ASCII below, which is the only honest way to hand-place pixels
at this size: what you read in the source is what the device draws. A motif is shared
by every row on its ladder (that is the point of a ladder), and the footer is what
tells the rungs apart.
"""

import argparse
import os
import struct
import sys
import zlib

sys.path.insert(0, os.path.dirname(os.path.abspath(__file__)))
from gen_assets import decode_png_rgba  # noqa: E402:  the atlas's own reader

SIZE = 20
MOTIF_ROWS = 14          # rows 0..13; 14..19 are the footer's
INK = (255, 255, 255, 255)
BARE = (255, 255, 255, 0)

REPO = os.path.dirname(os.path.dirname(os.path.abspath(__file__)))
ICONS = os.path.join(REPO, "assets", "icons")


# --- The three footers -------------------------------------------------------
# Measured off the shipped family rather than invented, so a new rung sits in the
# same grid as the ones beside it. Each returns rows keyed by y.

def tally(n):
    """A ladder rung: `n` marks, 2px wide, pitch 4, centred. Rows 15..17.

    Five marks fill the cell (start x = 1), so a sixth rung WRAPS rather than packing
    the pitch tighter: five marks on a first line and the remainder centred on a
    second, each line two rows tall (14..15 and 17..18). Counting stays "five, and
    one more" (the way a hand keeps a tally), instead of six marks too close to
    tell apart at x1.75. That also caps a ladder at ten rungs, which is more than
    any has.
    """
    if n > 5:
        if n > 10:
            raise ValueError("tally(%d) is past the two lines a footer holds" % n)
        rows = {}
        for ys, k in (((14, 15), 5), ((17, 18), n - 5)):
            line = [" "] * SIZE
            for i in range(k):
                x = 11 - 2 * k + 4 * i
                line[x] = line[x + 1] = "#"
            for y in ys:
                rows[y] = "".join(line)
        return rows
    rows = {}
    start = 11 - 2 * n           # BOSS_FIRST..BOSS_100 solve to exactly this
    if start < 0:
        raise ValueError("tally(%d) runs off the cell" % n)
    for y in (15, 16, 17):
        line = [" "] * SIZE
        for i in range(n):
            x = start + 4 * i
            line[x] = line[x + 1] = "#"
        rows[y] = "".join(line)
    return rows


def bar():
    """"All of them": a full-width rule. Rows 16..17, x 2..17 (FULL_LINE_TROJAN)."""
    line = "".join("#" if 2 <= x <= 17 else " " for x in range(SIZE))
    return {16: line, 17: line}


def chevron():
    """"Took one deep": a narrowing wedge. Rows 15..17 (DEEP_LINE_TROJAN)."""
    rows = {}
    for i, y in enumerate((15, 16, 17)):
        lo, hi = 2 + i, 15 - i
        rows[y] = "".join("#" if lo <= x <= hi else " " for x in range(SIZE))
    return rows


def shelf():
    """"All of them, alive, at once": the bar under two uprights. Rows 15..17.

    The ARCH collection rows (a whole line, the whole roster, one of every family) are
    the only ones whose claim is about a MOMENT rather than a lifetime, and bar() cannot
    carry that distinction on its own: FULL_LINE_WORM ("raised them all") and WING_WORM
    ("all five on the shelf together") would otherwise be the same picture. The uprights
    are what makes the rule a shelf: the same full-width bar, bracketed.
    """
    posts = "".join("#" if x in (2, 3, 16, 17) else " " for x in range(SIZE))
    return {15: posts, 16: posts,
            17: "".join("#" if 2 <= x <= 17 else " " for x in range(SIZE))}


def plain():
    """No footer: a one-off Event row, which has no rung to be on."""
    return {}


def line_mark():
    """No footer AND no footer band: the motif's ink re-centred in the whole cell.

    Not an achievement at all. A creature line's own row glyph (ICON_LINE_*, on the
    'Pedia's line sections and the arcade cabinets) is the same mark that line's
    FULL_LINE/DEEP_LINE/WING rows wear, and it is drawn from them here so that a
    retouch to the mark is a retouch to every place the line is named. With nothing
    under it, keeping it pinned to rows 0..13 would leave it sitting high in its cell
    beside the hand-drawn line glyphs, which are centred.
    """
    return None


# --- Inheriting a motif ------------------------------------------------------

def inherit(icon_name):
    """The motif rows (0..13) of an already-shipped glyph.

    A new rung on an EXISTING ladder must carry that ladder's own motif, and copying
    the pixels is the only way to guarantee it still does after someone retouches the
    original. Returns a marker the builder resolves, so the read happens at render
    time rather than at import time.
    """
    return ("@inherit", icon_name)


def from_item(item_id):
    """A dish's own inventory glyph (ICON_ITEM_<ID>), centred in the motif band.

    A "cook this one dish" row is about a specific plate, and the player already knows
    that plate by sight off the ITEMS list, so the honest picture is the one they have
    been looking at, read here rather than redrawn. Same reason inherit() exists: two
    hand-drawn pictures of one thing drift, and a copy taken at render time cannot.

    Item glyphs are composed in a 20x20 cell and a motif gets rows 0..13, so the content
    box is centred VERTICALLY in the band. x is left exactly as the item drew it: the
    item is already composed across the full width, and re-centring an odd-width glyph
    would knock a symmetric one off its axis.

    A dish whose ink is taller than the band is simply not one this takes: cropping a
    20-row composition into 14 loses a feature or thins a stroke, and both are worse than
    a motif drawn for the band. Author that one in MOTIFS like every other.
    """
    return ("@item", item_id)


# --- The motifs --------------------------------------------------------------
# Rows 0..13. Authored as ASCII: '#' is ink, anything else is bare.

MOTIFS = {}

# ROCK THE DOCK: a deck on pilings under a mooring bollard. The arena's identity is
# the DOCK, and the tally carries the rung, which is the division of labour every
# ladder here uses.
MOTIFS["dock"] = """
.......####.........
.......####.........
......######........
..################..
..################..
..################..
....##........##....
....##........##....
....##........##....
....##........##....
....##........##....
....##........##....
....##........##....
....................
"""

# UNDERDOG: the short fighter, marked, beside the tall one it put out. The mark is
# what makes it a result rather than two bars: without it this is a chart.
MOTIFS["underdog"] = """
....................
....##..............
...####.............
....##..............
..........########..
..........########..
..........########..
..........########..
..######..########..
..######..########..
..######..########..
..######..########..
..######..########..
..######..########..
"""

# PUNCHING UP: an arrow through a broken ceiling. The break is the point: the bar is
# the Daemon band the row is about arriving without.
MOTIFS["punchup"] = """
.####...####...####.
.####...####...####.
....................
.........##.........
........####........
.......######.......
......########......
.....##########.....
....############....
........####........
........####........
........####........
........####........
........####........
"""

# ENLISTED: a shield cleaved down the middle. Two sides, and the whole of enlisting is
# picking one. Reads as the CREW slot's shield (ICON_CREW) at a fifth of the cell.
MOTIFS["enlisted"] = """
....................
..#######..#######..
..#######..#######..
..#######..#######..
..#######..#######..
..#######..#######..
..#######..#######..
...######..######...
....#####..#####....
.....####..####.....
......###..###......
.......##..##.......
........####........
........####........
"""

# The Metamorphic line's own mark, the bell. The same mark NEVER_SEEN and DEEP_COVER
# carry (ASSET_MANIFEST.md §S: "both the line's bell"). Solid here: the hollow one is spoken for, it
# means the hatch run that was never spotted.
MOTIFS["bell"] = """
....................
....................
........####........
......########......
.....##########.....
....############....
....############....
...##############...
...##############...
..################..
..################..
...##..##..##..##...
...##..##..##..##...
....................
"""


# DUEL WON: one fighter standing, one toppled. The FIRST_DUEL glyph says a duel was
# FOUGHT (two packets crossing); this ladder counts the ones that ended, so what it
# draws is the ending rather than the exchange.
MOTIFS["duel_won"] = """
....................
....................
..######............
..######............
..######............
..######............
..######............
..######............
..######............
..######............
..######............
..######..##########
..######..##########
....................
"""

# THE HANDSHAKE FLAG, three ways: carried off, behind a shield, and planted.
MOTIFS["flag_take"] = """
....................
....##..............
....########........
....###########.....
....###########.....
....########........
....##..............
....##..............
..............##....
..............####..
..################..
..################..
..............####..
..............##....
"""

MOTIFS["flag_defend"] = """
..################..
..################..
..##............##..
..##..##........##..
..##..######....##..
..##..########..##..
..##..######....##..
..##..##........##..
..##..##........##..
...##..........##...
....##........##....
.....###....###.....
.......######.......
.........##.........
"""

MOTIFS["flag_hold"] = """
......##............
......########......
......###########...
......###########...
......########......
......##............
......##............
......##............
......##............
....######..........
..##########........
..################..
..################..
....................
"""

# THE STOVE: a pan over flame. Deliberately not the CUISINE bowl: that ladder counts
# dishes HELD, and this one counts dishes cooked, which is a stove and not a table.
MOTIFS["stove"] = """
....................
....................
.................##.
..#################.
..#################.
..###############...
...#############....
....###########.....
....................
......##......##....
.....####....####...
.....####....####...
......##......##....
....................
"""

# THE PALATE: a plate with a fork laid across it. The kitchen ladder beside it
# (CUISINE, a bowl) counts dishes the OPERATOR has got hold of; this one counts what one
# pet has actually eaten, and a cleared plate is the picture of that. Two motifs rather
# than one shared bowl for exactly that reason: they are different claims, and a reader
# who cannot tell the rows apart cannot tell the claims apart either.
MOTIFS["palate"] = """
....................
....................
....##..############
....##..############
....##..##........##
....##..##........##
....##..##........##
..######..........##
....##....##....##..
....##......####....
....##..............
....##..............
....##..............
....................
"""

# THE FAVOURITE. The palate's plate with a heart over it in place of the fork: the
# same table, and the one dish on it this pet loves. A one-off, so it wears no footer.
MOTIFS["favourite"] = """
....................
.....###....###.....
....#####..#####....
....############....
.....##########.....
......########......
.......######.......
........####........
....................
...##############...
...##############...
...##..........##...
....##........##....
.....##########.....
"""

# THE REPERTOIRE: a stack of move cards, the top one dealt clear of the rest. The moves
# ladder counts what ONE pet has learned of everything it could, which is a hand being
# collected rather than a shelf being filled.
MOTIFS["repertoire"] = """
....................
......############..
......############..
......##........##..
....############..##
....############....
....##........##....
..############......
..############......
..##........##......
..##........##......
..############......
..############......
....................
"""

# THE QUOTE BOARD: a framed grid with cells open and closed, which is what a
# Decryptogram mid-solve actually looks like.
MOTIFS["cipher"] = """
....................
..################..
..##............##..
..##..####..##..##..
..##..####..##..##..
..##............##..
..##..##..####..##..
..##..##..####..##..
..##............##..
..##..####..##..##..
..##..####..##..##..
..##............##..
..################..
....................
"""

# PEERS. A bus with operators hanging off it, the same read ICON_PEERS uses for the
# slot: the roster of who this device has heard, not a crowd of figures.
MOTIFS["peers"] = """
....................
....................
..################..
..################..
...##....##....##...
...##....##....##...
..####..####..####..
..####..####..####..
..####..####..####..
..####..####..####..
....................
....................
....................
....................
"""

# STEPS: two prints on a trail. Sparse on purpose: a walk is the one explore row that
# measures distance rather than what was found at the end of it.
MOTIFS["steps"] = """
....................
..####..............
.######.............
.######.............
.######.............
..####..............
..##..##............
....................
..........####......
.........######.....
.........######.....
.........######.....
..........####......
..........##..##....
"""

# THE RACK: a frame of stacked units. Distinct from SECOND_INSTANCE's two side-by-side
# stacks, which is a glyph about a PAIR; this one is about how full the rack is.
MOTIFS["rack"] = """
....................
..################..
..##............##..
..##..########..##..
..##............##..
..##..########..##..
..##............##..
..##..########..##..
..##............##..
..##..########..##..
..##............##..
..################..
....................
....................
"""

# SEEN: an eye. The third bestiary axis needed a mark that is not a creature: raising
# and defeating both already own one, and only this row is about merely looking.
MOTIFS["eye"] = """
....................
....................
......########......
....############....
..####........####..
.###....####....###.
.##....######....##.
.##....######....##.
.###....####....###.
..####........####..
....############....
......########......
....................
....................
"""

# A TITLE: a medal on its ribbon. Earned for a cleared zone, but drawn as the receipt
# rather than the zone, so it cannot be mistaken for the AREA rows beside it.
MOTIFS["title"] = """
....................
.......######.......
.....##########.....
....####....####....
....##........##....
....##........##....
....####....####....
.....##########.....
.......######.......
......##....##......
.....##......##.....
.....##......##.....
....##........##....
....................
"""

# FRAGGER: a crossed-out fragment over the beam that is coming for it, and the scan head.
MOTIFS["cab_fragger"] = """
....................
...##############...
...##.##....##.##...
...##...####...##...
...##...####...##...
...##.##....##.##...
...##############...
.........##.........
.........##.........
.........##.........
........####........
..################..
..################..
....................
"""

# SAFE_HANDS. A file dropping into the head's cupped hands: FRAGGER's catch.
MOTIFS["catch"] = """
....................
......########......
......########......
......########......
....................
.........##.........
.......######.......
........####........
.........##.........
....................
..##............##..
..##............##..
..################..
..################..
"""

# --- The five arcade cabinets ------------------------------------------------
# One per cabinet, each wearing its own GAME's mark: the shape TOWER_OF_FRAGGLE
# already set for a cabinet row. Not a cabinet silhouette with a mark inside it: at
# 20px the screen would be eight pixels across and every one of them would read alike.

# SPOT THE PHISH: a raft of eggs with the live one standing proud of the rest.
MOTIFS["cab_clutch"] = """
....................
.......####.........
..##...####...##....
.####..####..####...
.####..####..####...
.####..####..####...
..##...####...##....
.......####.........
....................
..################..
..################..
....................
....................
....................
"""

# ISOLATION PROTOCOL: the worm doubled back on itself, and the byte it is going for.
MOTIFS["cab_isolation"] = """
....................
..##############....
..##############....
..##................
..##................
..##############....
..##############....
................##..
................##..
..##############....
..##############....
....................
..........####......
..........####......
"""

# DISK DECRYPTION. A padlock over three tumblers, which is the board's whole shape:
# three slots, and a key either falls or it does not.
MOTIFS["cab_decryption"] = """
....................
......########......
....############....
....####....####....
....####....####....
..################..
..################..
..####..####..####..
..####..####..####..
..################..
..################..
..################..
....................
....................
"""

# DECRYPTOGRAM: letters standing open in a line with the closed cells between them.
# The QUOTES ladder draws the whole framed board; this is one line off it.
MOTIFS["cab_cryptogram"] = """
....................
....................
..####..####..####..
..####..####..####..
....................
..####..##....####..
..####..##....####..
....................
..##....####..####..
..##....####..####..
....................
..####..####..##....
..####..####..##....
....................
"""

# CHROMATOPHORE: the line's bell, PARTED. The set of three bell glyphs differ only in
# treatment (ASSET_MANIFEST.md §S): solid is the line, hollow is the hatch run that
# was never spotted, and parted is the cabinet it is played on.
MOTIFS["cab_chroma"] = """
....................
........##.##.......
......####.####.....
.....#####.#####....
....######.######...
....######.######...
...#######.#######..
...#######.#######..
..########.########.
..########.########.
...##..##...##..##..
...##..##...##..##..
....................
....................
"""

# --- The kitchen's older ladders ---------------------------------------------
# These rows shipped before this file existed and have been wearing each other's art
# since. Their motifs are new; the CUISINE rungs inherit, because that ladder's own
# motif is already drawn and only its later rungs were missing.

# METHODS KNOWN: a chef's hat. The kitchen now has three ladders and they must not be
# one picture: CUISINE draws the BOWL (dishes held), SERVICE draws the STOVE (dishes
# cooked), and this draws the person who was taught, which is what a recipe is.
MOTIFS["recipes"] = """
....................
.....##########.....
...##############...
..################..
..################..
..################..
...##############...
....############....
....############....
....##..##..##......
....############....
....############....
....................
....................
"""

# TIRAMISUDO: layers under a dusting. The only food that permanently upgrades the pet,
# so it is the one dish worth drawing as something built rather than served.
MOTIFS["tiramisudo"] = """
..##...##...##...##.
....................
..################..
..################..
....................
..################..
..################..
....................
..################..
..################..
....................
..################..
..################..
....................
"""

# SPARE RIBS. A rack: the trimmed end, then two ribs. The ITEMS glyph is the same rack
# running off the bottom of its cell, which is what a rack does on a counter; here it is
# the whole thing, because a motif that stops at the band edge reads as cut off.
MOTIFS["spare_ribs"] = """
......#######.......
...###########......
.###############....
.################...
.#################..
.######...########..
......############..
...###############..
.###############....
.################...
.#################..
.######...########..
......############..
...###############..
"""

# BUFFER OVERFLOAT: the glass, stem and foot. The ITEMS glyph stands a row taller on a
# longer stem; the drink is the bowl and the base, so the stem is what gives here.
MOTIFS["buffer_overfloat"] = """
.....###########....
.....###########....
......#......##.....
......#......##.....
......#......##.....
.......#######......
.......#######......
........#####.......
.........##.........
.........##.........
.........##.........
.........##.........
......########......
......########......
"""

# PORTRIDGE: a bowl, steaming, and nothing else. The method that changes nothing, so
# the glyph is deliberately the plainest thing in the pantry.
MOTIFS["portridge"] = """
....................
....................
.......##...##......
......##...##.......
....................
..################..
..################..
..################..
...##############...
...##############...
....############....
.....##########.....
......########......
....................
"""

# RECURSIVE TURDUCKEN: three domes, each inside the last. The row is called Base Case
# and the joke only works if a reader can count the nesting, so the sizes step hard.
MOTIFS["turducken"] = """
....................
....................
........####........
.......######.......
......########......
....................
......########......
.....##########.....
....############....
....................
....############....
...##############...
..################..
....................
"""

# --- The ARCH shelf's own three ----------------------------------------------

# A SPECIMEN JAR with something alive in it. The zoology ladder's mark: the rack motif
# beside it is about how full the shelf is, and this one is about what is ON it. A
# kept creature, not a parked one. Drawn INSET from x=4: shelf() puts its uprights at
# x=2..3 and 16..17, and a jar whose walls landed on them would read as one tall
# container rather than as a jar standing on a shelf.
MOTIFS["jar"] = """
.......######.......
.......######.......
.........##.........
.....##########.....
....##........##....
....##........##....
....##..####..##....
....##.######.##....
....##.######.##....
....##..####..##....
....##........##....
....##........##....
....############....
....................
"""

# ONE OF EACH. A clade: specimens on their own branches off one trunk. Three tips
# rather than five, for the same reason the tally tops out at five marks: past that the
# strokes merge. What the row counts is in its prose; what the glyph says is FAMILIES.
MOTIFS["clade"] = """
..####..####..####..
..####..####..####..
...##....##....##...
...##....##....##...
...##############...
.........##.........
.........##.........
.........##.........
.........##.........
......########......
......########......
....................
....................
....................
"""

# THE RACK WITH NOTHING FREE: the same frame as the "rack" motif above, with every bay
# packed instead of shelved. The pair is deliberate: one glyph is a shelf you are still
# filling, the other is the moment it stopped having room.
MOTIFS["rack_full"] = """
....................
..################..
..##............##..
..##.##########.##..
..##.##########.##..
..##............##..
..##.##########.##..
..##.##########.##..
..##............##..
..##.##########.##..
..##.##########.##..
..################..
....................
....................
"""

# COPIES: identical cards cascading off one another. Not the two towers
# SECOND_INSTANCE draws (that glyph is about a PAIR meeting, and it gates a line);
# this is a ladder about how deep the stack of one species goes.
MOTIFS["clones"] = """
....................
......##########....
......##########....
......##########....
....................
....##########......
....##########......
....##########......
....................
..##########........
..##########........
..##########........
....................
....................
"""

# --- The roster --------------------------------------------------------------
# One row per glyph: the achievement id it is drawn for, its motif, and its footer.
# A ladder is N entries over ONE motif, which is the whole reason the motifs above
# are named for subjects rather than for rows.

GLYPHS = [
    # ROCK THE DOCK's ladder: three rungs, one dock, a countable tally.
    ("ICON_ACH_DOCK_FIRST", "dock", tally(1)),
    ("ICON_ACH_DOCK_5", "dock", tally(2)),
    ("ICON_ACH_DOCK_25", "dock", tally(3)),
    # ...and its two SHAPE rows, which are not on that ladder and so carry no tally.
    ("ICON_ACH_DOCK_UNDERDOG", "underdog", plain()),
    ("ICON_ACH_DOCK_PUNCHING_UP", "punchup", plain()),
    # Enlisting: a one-off, like the two above.
    ("ICON_ACH_CREW_ENLISTED", "enlisted", plain()),
    # The Metamorphic line's pair, matching how the other four lines are drawn: the
    # line's mark under a bar for "raised them all", under a chevron for "took one deep".
    ("ICON_ACH_FULL_LINE_METAMORPHIC", "bell", bar()),
    ("ICON_ACH_DEEP_LINE_METAMORPHIC", "bell", chevron()),

    # --- The ladders the same change opened, one motif each ------------------
    ("ICON_ACH_DUEL_WIN_1", "duel_won", tally(1)),
    ("ICON_ACH_DUEL_WIN_10", "duel_won", tally(2)),
    ("ICON_ACH_DUEL_WIN_50", "duel_won", tally(3)),

    ("ICON_ACH_FLAG_TAKE_1", "flag_take", tally(1)),
    ("ICON_ACH_FLAG_TAKE_10", "flag_take", tally(2)),
    ("ICON_ACH_FLAG_TAKE_50", "flag_take", tally(3)),
    ("ICON_ACH_FLAG_DEFEND_1", "flag_defend", tally(1)),
    ("ICON_ACH_FLAG_DEFEND_10", "flag_defend", tally(2)),
    ("ICON_ACH_FLAG_DEFEND_50", "flag_defend", tally(3)),
    ("ICON_ACH_FLAG_HOLD_1", "flag_hold", tally(1)),
    ("ICON_ACH_FLAG_HOLD_10", "flag_hold", tally(2)),
    ("ICON_ACH_FLAG_HOLD_50", "flag_hold", tally(3)),

    ("ICON_ACH_SERVICE_1", "stove", tally(1)),
    ("ICON_ACH_SERVICE_25", "stove", tally(2)),
    ("ICON_ACH_SERVICE_100", "stove", tally(3)),

    ("ICON_ACH_QUOTES_1", "cipher", tally(1)),
    ("ICON_ACH_QUOTES_10", "cipher", tally(2)),
    ("ICON_ACH_QUOTES_50", "cipher", tally(3)),
    ("ICON_ACH_QUOTES_ALL", "cipher", bar()),

    ("ICON_ACH_PEERS_1", "peers", tally(1)),
    ("ICON_ACH_PEERS_10", "peers", tally(2)),
    ("ICON_ACH_PEERS_50", "peers", tally(3)),

    ("ICON_ACH_STEPS_1K", "steps", tally(1)),
    ("ICON_ACH_STEPS_10K", "steps", tally(2)),
    ("ICON_ACH_STEPS_100K", "steps", tally(3)),

    ("ICON_ACH_RACK_3", "rack", tally(1)),
    ("ICON_ACH_RACK_6", "rack", tally(2)),

    ("ICON_ACH_SEEN_12", "eye", tally(1)),
    ("ICON_ACH_SEEN_ALL", "eye", bar()),

    ("ICON_ACH_TITLE_FIRST", "title", tally(1)),
    ("ICON_ACH_TITLES_ALL", "title", bar()),

    # --- The five cabinets that had no row of their own ----------------------
    # Each is now the first rung of its cabinet's own ladder (the long tail, below), so
    # it wears the one mark the rungs above it count up from.
    ("ICON_ACH_CAB_CLUTCH", "cab_clutch", tally(1)),
    ("ICON_ACH_CAB_ISOLATION", "cab_isolation", tally(1)),
    ("ICON_ACH_CAB_DECRYPTION", "cab_decryption", tally(1)),
    ("ICON_ACH_CAB_CRYPTOGRAM", "cab_cryptogram", tally(1)),
    ("ICON_ACH_CAB_CHROMA", "cab_chroma", tally(1)),

    # --- Rungs added to ladders that already shipped -------------------------
    # These INHERIT rather than redraw: the motif belongs to the ladder, so a new rung
    # taking a copy is the only way it still matches after the original is retouched.
    ("ICON_ACH_STACK_100", inherit("ICON_ACH_STACK_50"), tally(4)),
    ("ICON_ACH_SPECIES_ALL", inherit("ICON_ACH_SPECIES_12"), bar()),
    ("ICON_ACH_DEEP_LINE_WORM", inherit("ICON_ACH_FULL_LINE_WORM"), chevron()),

    # --- The kitchen's older debt --------------------------------------------
    # CUISINE's three middle rungs, taking the ladder's own bowl off its first rung.
    ("ICON_ACH_CUISINE_25", inherit("ICON_ACH_CUISINE_3"), tally(3)),
    ("ICON_ACH_CUISINE_60", inherit("ICON_ACH_CUISINE_3"), tally(4)),
    ("ICON_ACH_CUISINE_120", inherit("ICON_ACH_CUISINE_3"), tally(5)),
    # ...and its capstone, which is REDRAWN rather than left alone. It shipped wearing
    # tally(3), which was right when it was the third rung of three and is now the same
    # picture as CUISINE_25. A capstone is a bar in this grammar anyway ("all of them"
    # is not a count), so the fix and the convention are the same edit.
    ("ICON_ACH_CUISINE_ALL", inherit("ICON_ACH_CUISINE_3"), bar()),

    # --- What ONE PET has got through ----------------------------------------
    # The per-pet halves of the two collections. They sit apart from CUISINE and from the
    # move rows above because they measure a creature rather than a device: a new egg
    # starts both of these over, which is the whole reason they are worth chasing twice.
    ("ICON_ACH_PALATE_10", "palate", tally(1)),
    ("ICON_ACH_PALATE_30", "palate", tally(2)),
    ("ICON_ACH_PALATE_75", "palate", tally(3)),
    ("ICON_ACH_PALATE_ALL", "palate", bar()),
    ("ICON_ACH_FAVOURITE_FOOD", "favourite", plain()),
    ("ICON_ACH_REPERTOIRE_10", "repertoire", tally(1)),
    ("ICON_ACH_REPERTOIRE_25", "repertoire", tally(2)),
    ("ICON_ACH_REPERTOIRE_50", "repertoire", tally(3)),

    ("ICON_ACH_RECIPES_1", "recipes", tally(1)),
    ("ICON_ACH_RECIPES_10", "recipes", tally(2)),
    ("ICON_ACH_RECIPES_30", "recipes", tally(3)),
    ("ICON_ACH_RECIPES_60", "recipes", tally(4)),
    ("ICON_ACH_RECIPES_ALL", "recipes", bar()),

    ("ICON_ACH_COOK_TIRAMISUDO", "tiramisudo", plain()),
    ("ICON_ACH_COOK_PORTRIDGE", "portridge", plain()),
    ("ICON_ACH_COOK_TURDUCKEN", "turducken", plain()),

    # The rest of the EPIC tier: one row per dish, each wearing the dish.
    ("ICON_ACH_COOK_ESCALOPE", from_item("privilege_escalope"), plain()),
    ("ICON_ACH_COOK_SPARE_RIBS", "spare_ribs", plain()),
    ("ICON_ACH_COOK_RACELETTE", from_item("racelette"), plain()),
    ("ICON_ACH_COOK_OVERFLOAT", "buffer_overfloat", plain()),
    ("ICON_ACH_COOK_PROFILEROLE", from_item("profilerole"), plain()),

    # --- The ARCH shelf: how full it is, and what is on it -------------------
    # The headcount ladder's upper rungs, INHERITING the rack the first two wear.
    ("ICON_ACH_RACK_12", inherit("ICON_ACH_RACK_3"), tally(3)),
    ("ICON_ACH_RACK_24", inherit("ICON_ACH_RACK_3"), tally(4)),
    ("ICON_ACH_RACK_64", inherit("ICON_ACH_RACK_3"), tally(5)),
    # ...and the moment it ran out of room, which is not a rung on that ladder: the
    # ceiling it is measured against is one the player bought.
    ("ICON_ACH_NO_VACANCY", "rack_full", plain()),

    # The zoology ladder: different species KEPT, three rungs and a capstone. The
    # capstone takes the shelf rather than the bar: what it claims is "all of them at
    # once", which is the distinction shelf() exists to draw.
    ("ICON_ACH_ZOO_5", "jar", tally(1)),
    ("ICON_ACH_ZOO_12", "jar", tally(2)),
    ("ICON_ACH_ZOO_24", "jar", tally(3)),
    ("ICON_ACH_ZOO_ALL", "jar", shelf()),
    ("ICON_ACH_ZOO_FAMILIES", "clade", shelf()),

    # The five WINGS: each family's own mark (the same one its FULL_LINE row wears,
    # inherited rather than redrawn) under the shelf. Read beside those rows the pair
    # is legible on sight: a bar for a 'Pedia filled in over a hundred lifecycles, a
    # shelf for every one of them kept alive at the same time.
    ("ICON_ACH_WING_RANSOMWARE", inherit("ICON_ACH_FULL_PEDIA_L1"), shelf()),
    ("ICON_ACH_WING_PHISHING", inherit("ICON_ACH_FULL_LINE_PHISHING"), shelf()),
    ("ICON_ACH_WING_TROJAN", inherit("ICON_ACH_FULL_LINE_TROJAN"), shelf()),
    ("ICON_ACH_WING_WORM", inherit("ICON_ACH_FULL_LINE_WORM"), shelf()),
    # The bell is authored here rather than shipped as art first, so it is named, not
    # inherited: the same way FULL_LINE_METAMORPHIC takes it.
    ("ICON_ACH_WING_METAMORPHIC", "bell", shelf()),

    ("ICON_ACH_TWINS_3", "clones", tally(1)),
    ("ICON_ACH_TWINS_8", "clones", tally(2)),
    # --- The arcade's long tail ----------------------------------------------
    # Rungs above ladders that stopped where a casual player stops. Every one INHERITS
    # its ladder's motif. The three single rows at the foot of a ladder
    # (ARCADE_WINS_10, SUNK_COST, TOWER_OF_FRAGGLE) take their own motif back with the
    # one mark a first rung wears, so the rungs above them count up from it.
    ("ICON_ACH_ARCADE_500", inherit("ICON_ACH_ARCADE_100"), tally(4)),
    ("ICON_ACH_ARCADE_1000", inherit("ICON_ACH_ARCADE_100"), tally(5)),
    ("ICON_ACH_ARCADE_WINS_10", inherit("ICON_ACH_ARCADE_WINS_10"), tally(1)),
    ("ICON_ACH_ARCADE_WINS_50", inherit("ICON_ACH_ARCADE_WINS_10"), tally(2)),
    ("ICON_ACH_ARCADE_WINS_250", inherit("ICON_ACH_ARCADE_WINS_10"), tally(3)),
    ("ICON_ACH_ARCADE_WINS_1000", inherit("ICON_ACH_ARCADE_WINS_10"), tally(4)),
    ("ICON_ACH_SUNK_COST", inherit("ICON_ACH_SUNK_COST"), tally(1)),
    ("ICON_ACH_SUNK_COST_100", inherit("ICON_ACH_SUNK_COST"), tally(2)),
    ("ICON_ACH_SUNK_COST_500", inherit("ICON_ACH_SUNK_COST"), tally(3)),
    ("ICON_ACH_TOWER_OF_FRAGGLE", inherit("ICON_ACH_TOWER_OF_FRAGGLE"), tally(1)),
    ("ICON_ACH_CAB_CLUTCH_10", "cab_clutch", tally(2)),
    ("ICON_ACH_CAB_CLUTCH_50", "cab_clutch", tally(3)),
    ("ICON_ACH_CAB_CLUTCH_250", "cab_clutch", tally(4)),
    ("ICON_ACH_CAB_ISOLATION_10", "cab_isolation", tally(2)),
    ("ICON_ACH_CAB_ISOLATION_50", "cab_isolation", tally(3)),
    ("ICON_ACH_CAB_ISOLATION_250", "cab_isolation", tally(4)),
    ("ICON_ACH_CAB_DECRYPTION_10", "cab_decryption", tally(2)),
    ("ICON_ACH_CAB_DECRYPTION_50", "cab_decryption", tally(3)),
    ("ICON_ACH_CAB_DECRYPTION_250", "cab_decryption", tally(4)),
    ("ICON_ACH_CAB_CRYPTOGRAM_10", "cab_cryptogram", tally(2)),
    ("ICON_ACH_CAB_CRYPTOGRAM_50", "cab_cryptogram", tally(3)),
    ("ICON_ACH_CAB_CRYPTOGRAM_250", "cab_cryptogram", tally(4)),
    ("ICON_ACH_CAB_CHROMA_10", "cab_chroma", tally(2)),
    ("ICON_ACH_CAB_CHROMA_50", "cab_chroma", tally(3)),
    ("ICON_ACH_CAB_CHROMA_250", "cab_chroma", tally(4)),
    ("ICON_ACH_CAB_STACKER_10", inherit("ICON_ACH_TOWER_OF_FRAGGLE"), tally(2)),
    ("ICON_ACH_CAB_STACKER_50", inherit("ICON_ACH_TOWER_OF_FRAGGLE"), tally(3)),
    ("ICON_ACH_CAB_STACKER_250", inherit("ICON_ACH_TOWER_OF_FRAGGLE"), tally(4)),
    # ...and the other ladders a habit walks off the top of.
    ("ICON_ACH_SERVICE_500", "stove", tally(4)),
    ("ICON_ACH_STACK_250", inherit("ICON_ACH_STACK_50"), tally(5)),
    ("ICON_ACH_DOCK_100", "dock", tally(4)),

    # --- FRAGGER -------------------------------------------------------------
    # Its cabinet ladder counts up like every other cabinet's; the BEST row takes the
    # chevron, "took one deep", and the catch row is a one-off with no rung to be on.
    ("ICON_ACH_CAB_FRAGGER", "cab_fragger", tally(1)),
    ("ICON_ACH_CAB_FRAGGER_10", "cab_fragger", tally(2)),
    ("ICON_ACH_CAB_FRAGGER_50", "cab_fragger", tally(3)),
    ("ICON_ACH_FRAG_STORM", "cab_fragger", chevron()),
    ("ICON_ACH_SAFE_HANDS", "catch", plain()),

    # --- The second long tail: the non-arcade ladders a habit walks off ----------
    # Same treatment the arcade got: one rung above each top, inheriting the ladder's
    # motif. BOSS was already five deep, so its rung is the first to wrap the tally.
    ("ICON_ACH_BOSS_250", inherit("ICON_ACH_BOSS_FIRST"), tally(6)),
    ("ICON_ACH_STEPS_500K", "steps", tally(4)),
    ("ICON_ACH_GENERATION_50", inherit("ICON_ACH_GENERATION_X"), tally(3)),
    ("ICON_ACH_DUEL_WIN_250", "duel_won", tally(4)),
    ("ICON_ACH_SHAKE_250", inherit("ICON_ACH_SHAKE_1"), tally(4)),
    ("ICON_ACH_BITS_250K", inherit("ICON_ACH_BIT_BARON"), tally(3)),

    # --- The line glyphs -----------------------------------------------------
    # Not achievements: each creature line's own row glyph, lifted off the mark its
    # FULL_LINE row already wears (see line_mark). Worm, Ransomware and Phishing are
    # hand-drawn instead, because each is also its line's hatch cabinet glyph, and the
    # cabinet is where the device names the line. Phishing's FULL_LINE mark in
    # particular is a hook with no eye, which on its own reads as the letter J.
    ("ICON_LINE_TROJAN", inherit("ICON_ACH_FULL_LINE_TROJAN"), line_mark()),
    ("ICON_LINE_METAMORPHIC", "bell", line_mark()),
]


def _read_rows(path, what):
    """A shipped PNG as SIZE rows of ASCII: the tool's one way of reading art back."""
    if not os.path.exists(path):
        raise ValueError("%s: no such glyph to take a motif from" % what)
    w, h, px = decode_png_rgba(path)
    if (w, h) != (SIZE, SIZE):
        raise ValueError("%s is %dx%d, want %dx%d" % (what, w, h, SIZE, SIZE))
    return ["".join("#" if px[(y * w + x) * 4 + 3] > 127 else "."
                    for x in range(w)) for y in range(h)]


def motif_rows(motif_name):
    """The motif's 14 ASCII rows, whether authored here or lifted off a shipped PNG."""
    if isinstance(motif_name, tuple) and motif_name[0] == "@inherit":
        rows = _read_rows(os.path.join(ICONS, motif_name[1] + ".png"),
                          "inherit('%s')" % motif_name[1])
        return rows[:MOTIF_ROWS]
    if isinstance(motif_name, tuple) and motif_name[0] == "@item":
        item_id = motif_name[1]
        what = "from_item('%s')" % item_id
        rows = _read_rows(os.path.join(ICONS, "ICON_ITEM_%s.png" % item_id.upper()),
                          what)
        ink = [y for y, r in enumerate(rows) if "#" in r]
        if not ink:
            raise ValueError("%s: nothing to centre" % what)
        body = rows[ink[0]:ink[-1] + 1]
        if len(body) > MOTIF_ROWS:
            raise ValueError("%s: %d rows of ink, the band holds %d; draw this one a "
                             "motif instead" % (what, len(body), MOTIF_ROWS))
        top = (MOTIF_ROWS - len(body)) // 2
        blank = "." * SIZE
        return [blank] * top + body + [blank] * (MOTIF_ROWS - top - len(body))
    return MOTIFS[motif_name].strip("\n").split("\n")


def build(motif_name, footer):
    """Compose a motif and a footer into a 20x20 bitmap of bools."""
    raw = motif_rows(motif_name)
    if footer is None:                      # line_mark(): centre the ink, no footer
        ink = [y for y, r in enumerate(raw) if "#" in r]
        body = raw[ink[0]:ink[-1] + 1]
        top = (SIZE - len(body)) // 2
        raw = ["." * SIZE] * top + body + ["." * SIZE] * (SIZE - top - len(body))
        footer = {}
    elif len(raw) != MOTIF_ROWS:
        raise ValueError("motif '%s' is %d rows, want %d (rows 14+ belong to the "
                         "footer)" % (motif_name, len(raw), MOTIF_ROWS))
    grid = [[False] * SIZE for _ in range(SIZE)]
    for y, line in enumerate(raw):
        if len(line) != SIZE:
            raise ValueError("motif '%s' row %d is %d wide, want %d"
                             % (motif_name, y, len(line), SIZE))
        for x, ch in enumerate(line):
            grid[y][x] = (ch == "#")
    for y, line in footer.items():
        for x, ch in enumerate(line):
            if ch == "#":
                grid[y][x] = True
    return grid


def to_rgba(grid):
    """The glyph as a flat RGBA buffer: what both the writer and --check compare."""
    px = bytearray()
    for row in grid:
        for on in row:
            px += bytes(INK if on else BARE)
    return px


def to_png(px):
    """A 20x20 RGBA buffer as PNG bytes, with the standard library and nothing else.

    Hand-rolled for the same reason gen_worm_art.py's writer is: --check runs in the
    gates, so a fresh clone with a stock Python 3 has to be able to run this tool, and
    a third-party imaging library is exactly the dependency that rules out.
    """
    raw = bytearray()
    for y in range(SIZE):
        raw.append(0)                       # filter: none
        raw += px[y * SIZE * 4:(y + 1) * SIZE * 4]

    def chunk(tag, data):
        return (struct.pack(">I", len(data)) + tag + data
                + struct.pack(">I", zlib.crc32(tag + data) & 0xFFFFFFFF))

    return (b"\x89PNG\r\n\x1a\n"
            + chunk(b"IHDR", struct.pack(">IIBBBBB", SIZE, SIZE, 8, 6, 0, 0, 0))
            + chunk(b"IDAT", zlib.compress(bytes(raw), 9))
            + chunk(b"IEND", b""))


def ascii_art(grid):
    return "\n".join("".join("#" if c else "." for c in row) for row in grid)


def main():
    ap = argparse.ArgumentParser(description=__doc__.split("\n")[1])
    ap.add_argument("--check", action="store_true",
                    help="verify the committed PNGs match what this would write")
    ap.add_argument("--preview", metavar="ID",
                    help="print one glyph as ASCII instead of writing anything")
    args = ap.parse_args()

    if args.preview:
        want = args.preview.upper()
        for name, motif, footer in GLYPHS:
            if name.endswith(want) or name == want:
                print(name)
                print(ascii_art(build(motif, footer)))
                return 0
        sys.stderr.write("no glyph matching '%s'\n" % args.preview)
        return 2

    stale = []
    for name, motif, footer in GLYPHS:
        px = to_rgba(build(motif, footer))
        path = os.path.join(ICONS, name + ".png")
        if args.check:
            if not os.path.exists(path):
                stale.append(name + " (missing)")
                continue
            w, h, have = decode_png_rgba(path)
            # PIXELS, not bytes: two encoders can write the same glyph differently and
            # what this gate is about is whether the drawing changed.
            if (w, h) != (SIZE, SIZE) or bytes(have) != bytes(px):
                stale.append(name + " (differs)")
            continue
        with open(path, "wb") as f:
            f.write(to_png(px))
        print("wrote assets/icons/%s.png" % name)

    if args.check:
        if stale:
            sys.stderr.write("achievement glyphs are stale:\n  "
                             + "\n  ".join(stale) + "\n")
            return 1
        print("achievement glyphs in sync (%d)" % len(GLYPHS))
    return 0


if __name__ == "__main__":
    raise SystemExit(main())
