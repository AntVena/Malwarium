# Visual Language

The shared visual system every pet-side screen draws on: the **palette** (`PAL_CORE`), the
**font** (`FONT_UI`), the **icon system**, and the **layout grid**. Every screen defers its
colour/font/silhouette craft here so it is decided **once**.

This doc is a **system spec + constraints brief**, not finished pixels: it fixes the *roles,
sizes, tiers, and rules* that any particular hue, font face or silhouette then has to satisfy.
Architecture constants (×1.75 scale, 224×224 active + 8px bezel, the §4
pass-order) live in `src/core/render/RENDER_PIPELINE.md`: **referenced, not duplicated**. Assets resolve into
`ASSET_MANIFEST.md §E` (+ the icon tiers note).

---

## 0. Principles

1. **Low-res first.** Art must read at 128×128 logical *before* the ×1.75 upscale, if a
   glyph or icon isn't legible small, no scaling saves it.
2. **At-a-glance.** This is a ~4fps glance-and-go device, not a screen you study. One signal per
   channel; silhouettes and contrast over detail.
3. **High contrast, low literacy.** Strong figure/ground separation; clear letterforms; the
   shorthand label stays available. Cheap panels wash out: design over-contrasted, not subtle.
4. **Colour is reinforcing, never sole.** Every status meaning carries a **non-colour channel
   too** (position / shape / motion), so the UI survives a monochrome panel and colour-blind
   vision (§1.3). This formalises the same zone-colour rule the stat gauges use, for the whole UI.
5. **Restraint.** Small fixed palette, few sizes, consistent metaphor family (hardware /
   infosec motifs): the retro vpet read comes from discipline, not decoration.

---

## 1. Palette: `PAL_CORE`

### 1.1 Hardware reality

The framebuffer is **RGB565** (16-bit) on a 262K-capable ST7789. Plenty of
colour headroom, so the limit is **design discipline, not hardware**: `PAL_CORE` is a small,
fixed set of **named role tokens**. UI chrome only ever references a token, never a literal,
so a hue change reskins the whole UI from one place. (Pet sprites carry their own
per-creature colours within the same discipline; they are **not** part of `PAL_CORE`.)

### 1.2 Token model (roles, not hex)

| Group | Token | Used by | Notes |
|---|---|---|---|
| **Structural** | `paper` | base background | the "off" field; sprites/chrome sit on it |
| | `ink` | text, lines, default-lit gauge cells | primary foreground; must hit strong contrast on `paper` |
| | `ink-dim` | unfocused icons (50%), future stage nodes, gated rows | engine-derived from `ink` (manifest §A), not a separate hue |
| | `track` | carousel track strips (`UI_TRACK_BG`) | **solid** for legibility |
| | `accent` | focus/selection: `UI_CURSOR_BOX`, `UI_ROW_SEL`, `UI_CURSOR_ROW` | one hero colour; never reused for a status meaning |
| **Semantic (status zones)** | `calm` | gauge OK, care pips 0–2 (Good), healthy | luminance-ordered, **danger-ascending** |
| | `warn` | gauge Caution | |
| | `hot` | gauge Critical, care pips dying, Lockout band, Critical System Failure | always = danger, regardless of fill polarity |
| **Rarity** | `rarity-common` … `rarity-epic` | `UI_RARITY_TAG` (4 tiers); the ITEMS row ladder + its tinted glyph; VAULT cache rows | a dull→bright ramp; tier readable by ramp position, not hue memory |

Target size: **as few UI tokens as the job allows** (structural + semantic + rarity), plus the creature
palette outside `PAL_CORE`. Small enough for a coherent retro read; large enough to cover
every chrome need across the shipped screens.

### 1.3 Rules

- **`accent` ≠ any status token.** Selection must never be confusable with "danger": focus and
  alarm are different languages.
- **Status is dual-coded** (§0.4): `calm`/`warn`/`hot` never carry meaning **alone**. They ride
  on top of: gauge **fill level**, care-pip **count + gate**, and the Critical **pulse**. A
  grayscale screenshot of any screen must still be readable: that's the acceptance test.
- **Contrast budget:** `ink`-on-`paper` is the highest-contrast pair (text/numerics legibility
  on washed-out panels). `warn`/`hot` must also clear contrast on `paper` since they tint text
  (gauge numerics, Lockout digits).
- **Brightness/dim states are engine-derived**, not extra tokens: one master value per token
  (manifest §A), dimmed in engine.

### 1.4 Themes

A **theme** is a whole alternate set of these tokens: a `themes` block in `PAL_CORE.json`
naming only the tokens it overrides, with everything else falling through to the roles above.
`CFG › DEVICE › THEME` chooses one and the pick is persisted; because every colour on the
device is fetched through `palColor()`, the choice restyles the entire interface and no
drawing call is aware it happened. Sprite art keeps its own baked palette, so a creature
looks the same in every set. Which sets an operator may *choose* is content, not colour:
`src/core/content/content_themes.h` names the picker row each one is offered as, and what
unlocks it.

The rules in §1.3 are not the base set's: they are **every** set's, and a theme that broke
one would break exactly the screens with no words on them to fall back on. So they are
asserted for every row of the table by `test_theme_invariants`
(`test/test_native/test_theme.cpp`): the `calm`/`warn`/`hot` ordering, `ink`-on-`paper`
contrast, and the two ladders that are the whole non-colour channel of the board they carry.
The DISK DECRYPTION five and the CHROMATOPHORE three. Authoring a set is a design pass; the
ladders are the part of it that is not a matter of taste.

**Backdrops have their own two tokens.** `neon-lo` / `neon-hi` are a blue and a green that
exist only for `sceneTint`'s anchor list (`core/render/scene.cpp`): deliberately off `accent`'s
cyan and `calm`'s mint, so an engine-drawn place can be either colour without wearing a focus or
a state. Nothing in the interface may bind to them. The ramp's far end is also pulled to a fixed
fraction of the `paper`-to-`ink` span, which is what keeps a backdrop the same distance from the
text it is read under in every set, including the ones whose ink is dim, and the ones whose
paper is the bright end.

**Polarity is not one of the rules.** A light theme (`daylight`, `dot-matrix`) runs every
ladder the other way up: `paper` is the bright end, the status tints are *dark* because they
are read on white, and the decryption five descend from a rung just off the page instead of
climbing to one. None of that is a different kind of legibility, so every separation above is
stated as a distance and never as a direction, which is what makes a light set a block of
hexes rather than a second drawing path.

---

## 2. Typography: `FONT_UI`

### 2.1 Requirements

A single **pixel/bitmap** family (no anti-aliased vector: it smears at this size). Must be:

- **Legible at the size below.** UI chrome is drawn at native active resolution, not
  in the 128 authoring space, so a text size here is a real panel pixel and takes no upscale.
- **Disambiguated glyphs:** distinct `0/O`, `1/I/l`, `5/S`, `8/B`; load-bearing for gauge
  numerics, the Lockout countdown, the HackerTag editor (`A–Z 0–9 _`), and the FW version string.
- **Tabular (fixed-width) digits** so gauge values and countdowns don't reflow as they change.
- **Generous x-height, no condensed forms**: low-literacy legibility (§0.3).

### 2.2 Type size (active px)

**One size carries every role: an 8×8 cell on an 8px advance.** Titles, list rows, captions,
hints and numerics all render at it. `src/core/render/font.h`'s `kFontW` / `kFontH` /
`kFontAdvance`, drawn from the table `tools/gen_font.py` rasterises.

A pixel face is only crisp at the size it was drawn for and integer multiples of it, so the
size is not a free parameter: the sizes available are the cut's own **8** and, through
`drawText`'s whole-pixel `scale`, **16**. Anything between comes out anti-aliased, which §2.1
rules out: `gen_font.py` refuses to emit it rather than leaving that to be spotted on the
panel.

**8 is also the floor, and that is physical, not a preference.** The panel is 240×240 on a
1.54" square; 220 PPI, so one active pixel is 0.115mm and a UI pixel is a panel pixel (§0
architecture: chrome draws at native active res, no upscale). The cap band is rows 0–6 of the
cell, which puts cap height at **0.81mm** and the full cell at 0.92mm. A face cut smaller
(a 5px body, say) lands near 0.46mm, under what a held device can ask of a reader. So a
smaller companion cut for secondary copy is not an available move: there is nothing below
this to demote text into.

### 2.3 Weight, not size: the two cuts

Hierarchy therefore runs on **weight**, and `FontFace` (`src/core/render/font_glyphs.h`) is
that axis. `Regular` is what the TTF rasterises to; `Bold` is derived from it in the
generator, each scanline smeared a column right, so the two share `kFontW` / `kFontH` /
`kFontAdvance` **exactly**. It is derived for that reason, and not sourced as a second TTF: a
sourced bold arrives with its own advance, and every constant in `src/core/ui/layout.h` is
built on this one. Switching face moves nothing and costs a layout nothing.

**Reserve Bold for the one thing on a screen that outranks the rest.** Emphasis stops meaning
anything the moment two things claim it; position and `Pal::INK` vs `INK_DIM` carry the rest.
The header band's title (`drawHeaderBand`) is the claim every screen makes. A second claim
has to earn its place the same way: **Bold is allowed where the grayscale test (§1.3) fails
without it**, i.e. where the line that should lead is drawn in a colour that desaturates to
the level of the text it heads. Three places pass that test today, each with its reason at
the call site:

- **The CREW side roster** (`CrewScreen::drawTeam`): the focused crew's name is side-coloured, and
  in grayscale Blue lands at the motto's `ink-dim` level. Unfocused names are `ink` over a
  dim motto, so they stay Regular.
- **The CREW detail's Exploit name** (`CrewScreen::drawDetail`): `accent` over `ink` prose, which in
  grayscale sits between the prose and the dim readout above it.
- **The Decryptogram status line** (`cryptogram_screen.cpp`), the one line that says what the
  buttons want.

Where colour and position already separate the lines, Bold is not the lever: the CREW home
names its crew and its two sides in Regular for that reason. "Another screen uses Bold" is
never the reason on its own.

The smear is not free on the 7 cells that already span the box (`% @ M W _ m w`); they
thicken into their own counters, and `_` loses its rightmost column. The generated table names
them, counted off the rasterised data rather than written down. It reads as bold rather than
as damage on real copy: what breaks it is a run of consecutive wide glyphs, which no title
has. Replacing the derived cut with the family's own Bold, which would fix those 7, is a
sourcing job that changes nothing above.

A second **size** role at 16 stays untaken, and the reason is now on the record rather than
merely unexamined: at an 8px advance a 224px line holds 28 characters and at 16 it holds 14,
on a screen where the item detail page already truncates a name at 14. Weight buys the same
hierarchy for none of that width.

One family, not multiple faces: any replacement must satisfy §2.1 at whatever size it ships.

---

## 3. Icon system

### 3.1 Size tiers (logical)

Every icon snaps to one of **five tiers**; new icons pick the nearest. This keeps optical
weight consistent across the UI.

| Tier | Used by |
|---|---|
| **28×28** | carousel slot icons (8): `ICON_STAT…ICON_CFG` (manifest §A) |
| **20×20** | submenu row glyphs + content icons: `ICON_ITEM_*`, `ICON_MOD_*`, `ICON_SECTOR_*`, `ICON_LINE_*`, `ICON_MAINT_*`, `ICON_TRAIN_SIM`, `ICON_EXPL_*`, `UI_ALERT_HUNGER` |
| **16×16** | status glyphs: `ICON_SYS_*` (battery/wifi/SD). The parked `ICON_BTN_A/B/C` were drawn to this tier |
| **12×12** | inline log glyphs: `ICON_LOG_EVENT` (`item`/`warn`/`combat`) |
| **8×8** | inline TEXT-ROW glyphs: `ICON_FIGHT_*` (the combat VS grid). One `FONT_UI` cell, because a glyph that names a row of text has to sit IN that row, and every tier above stands taller than the row is, so it would push the row apart rather than label it. Author it as if it were a letter |

### 3.2 Silhouette + state rules

- **Reads as a silhouette before colour.** Recognisable in a single flat fill, so it survives
  the `ink-dim` state and a monochrome panel.
- **Single visual weight**, consistent corner/line treatment across the set: one hand.
- **One master per icon;** dim/bright (focused/unfocused) is engine brightness, not two files
  (manifest §A).
- **Shared metaphor family:** hardware + infosec motifs (drives, CPUs, racks, packets) so the
  set feels like one world.

### 3.3 The 8 slot icons

Concepts are **fixed** by the carousel (`docs/ORIENTATION.md`): Heart-w/-graph = STAT, USB =
ITEMS, joystick = GAMES, Wi-Fi globe = EXPL, fragmented HDD = MAINT, cracked CPU = MODS, rack =
ARCH, gear+terminal = CFG). Size 28×28, one master each, dim/bright in engine.

---

## 4. Layout grid

The per-screen grids, consolidated into one table: the zones to draw art against.
[`src/core/ui/layout.h`](../src/core/ui/layout.h) is the same grid as numbers, and it is what
every screen reads: `kMargin` · `kTitleY` · `kHeaderRule` · `kRowTop` · `kRowH` · `kRowIcon` ·
`kVisibleRows` · `kLineH`. A screen that wants a value off this grid names it for itself
(`kPickRowH`) rather than redefining one of those, so a deviation is visible
where it happens.

| Screen type | Vertical zones (logical, within 224×224 active) | Columns |
|---|---|---|
| **Canvas / carousel** | top track **40** · living area **144** · bottom track **40** | 4 × **56** per track |
| **Submenu (list/viewer)** | header band **24** (title at **6**, rule at **22**) · content **~200** · rows **28** → **6 rows** | full width |
| **Hacker sub-screen** | the submenu band, plus a context line at **28** ruled off at **44** | full width |
| **STAT vitals** | name+stage **~28** · gauge rows **~24** ea · care **~22** | full width |
| **Modal event** | full **224×224**, no header/track chrome |: |

Global: **8px bezel** (no UI) every edge; art drawn at **×1.75**, text and chrome at 1:1; **no
downscaling**.

### 4.0 Separation levers

A screen has three ways to set one thing apart from another: a **header**, **Bold**, or
**space** (a gap). `ink` vs `ink-dim` and position are a fourth, free channel and come first.
Header and Bold are free in pixels but lose meaning each time they are spent. Space is paid
out of a 224×224 panel. So spend each lever only on a distinction the cheaper channels
cannot carry:

- **A header names one group among several.** A header over the only group on the page
  (MOVES' slots, which each read `SLOT n`) marks nothing.
- **Bold follows §2.3**: the header title, plus the three stated exceptions.
- **Space separates blocks.** Lines inside a block keep the line pitch, and a verdict sits one
  footer gap under its block (§4.1).

**Movement points at what is in use.** Only the focused row of a list scrolls a name too long
for it; the rest stop on a whole character and end in three dots. Several names travelling at
once point at nothing, and nobody can read one while its neighbours move.

**A row of marks holds four.** Past that its last place gives way to a count (`+4`) and the full
list lives on a page: the habitat's buff row, with STAT's BUFFS behind it. The mark that explains
something the player would take for a fault comes first, where the count cannot hide it.

**In a list with a highlight bar, a dim name is one the player can't use.** The bar and `▸` already
say which row is picked, so every usable row's name is `ink`, focused or not. Dimming the rest too
makes a full list look shut (SHORTCUT TO's `REST & RESTORE` without its key is dim beside two rows
that work). The Hacker face's lists have no bar, and dim the rows that are not in focus.

### 4.1 Detail pages

A DETAIL page is what a list row opens onto: `item_detail`, `mod_detail`, `maint_detail`.
They are siblings and should read as siblings, so the three agreements below are the
contract rather than three independent choices.

**Dim means READOUT.** `Pal::INK_DIM` marks a measured fact: a magnitude, a tally, a
holding, a requirement that is currently satisfied. `Pal::INK` is reserved for the PROSE
that says what the thing does. That split is the page's whole grouping channel and the
only one that survives grayscale, so spending dim row-by-row (which makes it alternate and
mark nothing) spends the page's one free lever.

**A failing gate lights up.** A requirement drawn dim while it holds goes `HOT`/`WARN` the
moment it is the thing stopping you: MODS' `REQUIRES LVL n`, MAINT's `COST n B`. The word
carries it in grayscale; the colour is emphasis on top. Nothing else on a detail page takes
`HOT`: MODS' `ONE-SHOT` caveat is prose and draws in `ink`, so a locked one-shot mod has
one red line, the gate. A lit gate is the reason B is gone, so nothing under it says `LOCKED`.

**The verb is in the bar, not on the page.** Three rules, for every page and not only these:

1. The button bar says what each button does. The page does not repeat it, so a page with
   something to press has a bar.
2. `▸` means one thing: this is what you have selected. It never points at a verb, a status or a
   title, and a page with a single thing to do has no `▸` at all.
3. When B can do nothing, it leaves the bar, and the page says why: `- NOT ENOUGH BITS -`,
   `LOCKED - IN SLOT 2`, `- NO FREE RACK SLOT -`. A pick whose rows carry the reason themselves
   (TRADE IN's offers) already has. The Hacker face dims the verb instead of dropping it (§4.2).

What B would cost or displace is a fact rather than a verb, so it stays: MAINT's
`FAIL: +15 FRAG, +1 ERROR`, MOVES' `SWAPS OUT <move>`.

**The reason comes last.** Last in READING ORDER, not pinned to the panel's floor:
`item_detail` flows its HAVE/reason pair, and `mod_detail` its SLOT/gates/reason group, under
whatever the readout and prose actually drew (`drawSpecSheet` reports it; a ONE-SHOT caveat
hangs off the prose and counts as part of it), clamped at the reserve so a full panel stays
inside it. The pair's y therefore varies by row; the gap above it does not. `maint_detail` also
holds the payment picker (QUICK/TOOL/FRAGGER for a defrag, QUICK/STACKER for a scan), the one
detail page whose action takes a parameter. It is fenced off by pitch: 22px above its first row
and 28px below its last, against the 18px its rows keep between themselves.

### 4.2 Hint lines

The line naming what the buttons do is drawn one of two ways, one per face. On both, the
buttons are in `accent` and the words beside them are not (`drawButtonHint`): four pairs fill a
fight's band with one space between words, and the colour is what says where each begins.

- **Pet face: `drawHintBand`.** A filled `track` strip across the bottom 16px
  (`kHintBandH`), the copy centred in `ink`, words run together without dashes
  (`A NEXT  B OPEN  C BACK`). `tools/check_hint_bands.py` measures every band's copy
  against the canvas.
- **Hacker face: `drawHackerHint`.** A rule at `kActiveH - 26` and the verbs at
  `kActiveH - 20`. No fill; the secondary verbs `ink-dim` at the left, the one verb the
  screen exists for right-aligned, button and word both in `accent` (both dimmed when it can't
  fire right now). What a held
  B does stands in the header's right end (`drawHeaderHold`: `HOLD B OPEN ALL`), because the
  line is full of what the taps do.

**A's verb is NEXT wherever A walks a list**, a picker or a menu, because every one of
them steps through the same walk (`game_listnav.cpp`). Two other words cover what NEXT
would misdescribe:

- `A SWITCH` moves between the two or three answers to the one question a screen is
  asking, all on screen at once: fight or flee, feed or pay, which way to defrag, which reply
  to a riddle. There is no list to walk, only a choice to change.
- `A CYCLE` changes a VALUE in place: a HackerTag letter. A page whose answers
  are rows has a cursor to move, so its word is `A NEXT` however few they are.

A yes/no choice is the two-answer case and moves with `A TOGGLE`, never `A CHOOSE`.

**B's verb names the action when B does one thing** (`B BUY`, `B EQUIP`, `B FIGHT`,
`B HATCH`). When B does one of the four jobs every screen shares, it has one word each:

| B's job | Word | Not |
|---|---|---|
| go into the focused row (a list, a detail page, a picker) | `OPEN` | VIEW, PICK, SELECT, ENTER |
| say yes to an `InlineConfirm` or a YES/NO page | `CONFIRM` | COMMIT, OK |
| store a value a CFG page is showing | `SET` | APPLY |
| leave a result or a reader that is finished | `CONTINUE` | OK, DONE, GOT IT |
| take the focused row, when the rows are different actions | `DO` | CONFIRM, GO |
| spend the focused thing (an item, a move, an Exploit) | `USE` | CONFIRM, CAST |

CONFIRM is only ever the second press of a two-step action, so a band that says it promises
the player one more chance to back out. `B GO` is an action name (a warp goes somewhere).

**C's word is BACK** when C leaves the screen for the one it came from. When stepping back
means something more, the band says what (CONTRIBUTING, *Hard constraints*):

| C does | Word |
|---|---|
| closes an overlay over a screen that stays (the combat picker) | `CANCEL` |
| walks out of a shop or a visit | `LEAVE` |
| steps back to a level with a name (the ITEMS type tiles) | that name (`TYPES`) |
| answers the screen's question (a riddle) | the answer (`REFUSE`) |
| erases the cell behind a text caret | `DELETE` |

**Every list names all three buttons.** A screen whose neighbours say `A NEXT  B OPEN  C BACK`
and which says less looks broken, or as if the unnamed button does nothing. When B is refused,
the reason stands beside the dimmed verb (SHOP's `NOT ENOUGH BITS`).

**The exception rule.** A gesture that an upgrade grants is advertised only once the upgrade
is owned, so an unowned player's screen is the one where the upgrade never existed. The ITEMS
list (filter/type hints) and VAULT (bulk open) apply it. The rule is about the upgrade's word
alone: what the buttons do without it stays on the band, except on ITEMS, whose header is full: there
the hold takes `A NEXT`'s place.

---

## 5. UI Mode + caption

The carousel/label presentation is user-selectable in CFG. The visual system must
render all three:

| UI Mode | Slot/row renders as | Notes |
|---|---|---|
| **Icons + Label** *(default)* | icon **+** full-word caption | low-literacy default |
| **Icons only** | icon alone | once the icon set is learned |
| **Text only** | shorthand text (`STAT`/`ITEMS`/…) | for text-first users |

- **Caption = full word** (`ITEMS`, not `ITM`): clarity over terseness.
  `CAP_SLOT_LABEL` shows one caption, on the focused category only.
- Every category therefore needs **both** an icon and a shorthand (already true across the docs),
  so any mode is a pure render switch: no missing assets.

---

## 6. Assets → `ASSET_MANIFEST.md`

This system **locks existing manifest rows** rather than adding art. No art ID originates here:

- **§E `FONT_UI` / `PAL_CORE`:** `PAL_CORE` is the §1.2 token set, delivered as
  `assets/PAL_CORE.json`; `FONT_UI` is the §2 pixel family, delivered as Pixel Operator
  Mono's own 8px cut plus the bold §2.3 derives from it. UI chrome binds to a token, never a
  literal hex: that is what keeps a hue change a one-file reskin.
- **§A slot icons:** concepts fixed (§3.3); the **28×28 + dim/bright** spec is confirmed.
- **Icon size tiers (§3.1)** are a manifest note, so every future `ICON_*` row picks a tier.

---
