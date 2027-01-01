# Malwarium: the board

> **The one list of what's open.** Planning/design decisions, code TODOs, and art we'll need soon.
> Each item carries a **difficulty** (S/M/L/XL) so work can be dispatched without re-deriving
> context.
>
> **Anything completed and tested is DELETED from this list, not checked off.** This is a planning
> board, not a log: the code and `git log` are the only living history we need, and kept-around
> history just dilutes searches. Same for entries in flight: don't annotate what changed, describe
> what's left.
>
> **Only work someone should pick up.** A limit we have looked at and accepted is not an entry: it
> goes in the doc or comment beside the thing it limits, or nowhere.
>
> Don't reference this file from a code comment. It's transient by design; the comment isn't.

---

## How to read the difficulty column

**Difficulty:** `S` ≈ an afternoon, localized · `M` ≈ a session, one subsystem · `L` ≈ multi-file,
needs a save bump or new data model · `XL` ≈ architectural / cross-cutting / needs a design pass first.

**When testing something here, ask first whether a test is warranted**: does another test already
cover it? Does it matter if it fails? If it is worth one, manufacture the starting state rather than
building it up organically.

---

## 1. Code

### 1a. Ready to build

**Capture arming costs ~70KB and the AP ~58KB**, against ~126KB free with the radio idle (`[ap] down free=126408` → `[cap] armed free=56188`, measured on device). The captures are not what takes it: frames go straight to the SD card through a ~3KB ring. The cost is the Wi-Fi driver, which `powerUp` starts with `WIFI_INIT_CONFIG_DEFAULT()`, sized for a station that sends and receives. A receive-only sniffer can start it with fewer RX buffers and no TX or AMPDU buffers. | `net_capture.h`'s `powerUp`. | S | Needs one flash to measure the new `[cap] armed free=` and to confirm EAPOL is still heard. |

**The 'Pedia archive has no per-pet record.** A retired or corrupted pet's `SaveRecord`
keeps only `{id, status, generation}`, so the web 'Pedia names it by species and its record
line reads "generation N" where the fixture (`web/fixtures/pedia_state.js`) shows a
nickname and "N care mistakes · N days uptime · ...". The record needs to capture those
at CSF and retire time. | `save.h`'s `SaveRecord`, `game_crisis`, `pedia_state.cpp`'s
archive block. | L | Save bump. |

**Antivirus: give it viruses to thwart, or remove it.** A scan clears debuffs and the Replication
Ghost, but nothing in the game ever raises a debuff, and the ghost only comes from a failed quick
defrag, at critical Fragmentation, on a line that replicates. For any other pet it is a smaller defrag.
Either infections get real sources (wild fights, bad downloads, the CTF) with effects worth curing,
or MAINT loses the row and the ghost gets another cure. | `game_maint.cpp`'s `resolveMaint`,
`pet_model.cpp`'s `applyAntivirus`, `maint_screen.cpp`. | L | Needs the keep-or-cut decision first. |

**Depth gear cannot be traded between zones.** A bell is no use in the Crawl and a spool none in
the Dive. A trade
screen swaps one kind for the matching kind of the other zone at a loss, a rung down or several for
one. | Pairs read off `EndlessZoneDef::gearLoot` and `ItemEffect::zone`; a screen or a HACKER row,
with `GearChoices` (`gear_loadout.h`) deciding what matches what. | M | Needs the rate and the place. |

**The endless zones have no shops of their own.** A shop met on a DeepWeb Dive or a DarkWeb Crawl
(a walk event, or a warp key spent there) is Citrus Circuit's, name and stock, because `area()` falls
back to area 0 for a sector past the ladder. Each zone gets its own item and mod storefront, authored
for that zone. Borrowing the unlocking area's is not the answer: that area is not the zone. |
`EndlessZoneDef` (`content/areas/endless_zone.h`) gains the two `AreaStorefrontDef`s; `game_shop.cpp`
and `Game::warpDestinations` ask the zone. | M | Needs names, stock and prices for four storefronts. |

**A mode where Health does not come back.** Wanted, with nothing about it decided: how it plays, what
it gives the pet that walking cannot, and whether it earns a place beside two endless zones already.
Picking a buff after each floor, as in other games of this kind, is not wanted. | A design pass with
the owner. | L | Explore it together before any code. |

**The lines, one design at a time, then one balance pass over all of them.** The game design panel
goes over each line's fighting identity: all five, their moves and their mods have been through it, and
each has its identity card in `LINE_MOVE_IDENTITIES.md`. The balance pass has set the numbers: with
mixed kits every line wins 42% to 57% against the rest at levels 6, 18, 35 and 55, and each line's best
build of stats and mods comes out near the others'. Not every build has to win: a kit of a line's own
moves alone is allowed to be weak, and a young Phishing pet is meant to lean on Defense and Speed.
Left from it: a pet that puts nothing into Speed wins well under half its fights against pets built
on purpose, on every line but Metamorphic. A Speed mod on the Metamorphic line is worth twice any other line mod.
Last-area boss gauntlets fall to a fresh pet, since a boss takes the pet's level. **No release until the
owner has seen the changes.** Left failing until then, and not to be worked around:
`test_a_boss_pays_and_a_lost_gauntlet_costs` (a pet with no moves wins one round in which it should
lose), and the golden walks `chord`, `lists` and `idle` | The method is MAINTENANCE's game design panel; `content_passives.h`,
`content_moves.cpp`, `LINE_MOVE_IDENTITIES.md`. | L | With the owner, a line at a time. |

**One move per line that only the arena teaches.** A pet knows every move of its line from hatching,
so none is ever earned. A first title would teach it, and it must not be granted at hatch, taught by
a wild or rolled by a wildcard. Ideas so far: a Phishing hit that grows with Trust, a trap set
off by hand, every worm copy attacking at once, a wildcard that rolls twice. Ransomware's needs a
new idea. | `MoveLoadout::startingForLine`, `movesTaughtBy`, `buildWildPools`,
`game_tourney.cpp`. | M | After the line it belongs to has been through the panel. |

### 1h. PvP and the handshake CTF

- **One home for LINK.** Its mode is in CFG > RADIO, challenges are on the Hacker face's LINK, and the
  home network is reachable from both CREW and LINK MODE. Decide whether the settings live in CFG or
  on LINK, and make setting up, finding someone and fighting them one continuous path. Diff **M**,
  needs a design pass first.
- **A flag nearby announces itself to a hunter.** The alert covers the home network. A capture-mode
  operator still only learns of other flags by opening LINK, since an armed capture holds the radio
  and hears no HELLOs. Diff **M**.
- **The held flag shows on the home screen.** The countdown is only on LINK, so a holder cannot see
  that it is being hunted. Diff **S**.

### 1i. Hacker-face CREW: enlistment shipped, Red/Blue archetype layer open

- **The Red/Blue archetype layer + defensive mods.** Archetypes (Operators: Botmaster/Insider
  Threat/Ghost vs. Guardians: Orchestrator/Watchdog/Dispatcher) and the Honeypot (decoy flag) /
  IDS (warns when a nearby scan matches your flag) mods have no code. They build on the
  handshake CTF (`link_play.h`). Diff **XL**: needs a first design pass reconciling the
  ability list against what's shipped.
- **What "defender of that network" buys you.** The home network is recorded and shown but has no
  mechanical consequence beyond gating enlistment. Diff **M**.

---

## 2. Art

Engine slots for most of these exist (they render via placeholder or text today), so they are
**drop-in the moment they're drawn**. Sizes are logical px; bind colour to `PAL_CORE` tokens.
Inventory: `assets/ASSET_MANIFEST.md`.

### 2a. Placeholder → final art

These read fine by name + pips today; final art is polish, dropped in where it lands. Roughly
high→low value:

- **Six archetype icons** (`ICON_ARCHETYPE_*`): cosmetic accompaniment to §1i; parked in `_attic/`.

### 2b. New art implied by unbuilt features

These come with the features above rather than ahead of them. The `ICON_SECTOR_*` glyph family is
drawn and live on the EXPL zone picker.

**A backdrop is not a sheet.** A place is engine-drawn. One file under `core/render/scenes/`,
palette-anchored tables composed against a `SceneGround` the screen supplies. Named by a
`SceneId` and reached through `core/render/scenes.h`. An area names its own on `AreaDef::scene`
beside the glyph it already names; a prize background names one from wherever prizes are held,
which is why the id could never hang off `AreaDef` alone. The whole contract is in
`core/render/RENDER_PIPELINE.md`, and `tools/dump_frame.cpp`'s `scene:<name> floor:<row>` is how
you look at one.

- **The one place still unauthored** is a prize, Sunset Colonnade, which has no earner picked
  out yet and should not be authored until it does. ~60 lines against the primitives that
  already exist, plus its row in `content/content_backgrounds.h` and something that earns it.
  Diff **S**.
- **Backdrop brightness, and one colour for lights. Once the screens are locked.** Every scene
  is held well under `ink` (`test_scene.cpp`), so on the value ramp a scene's brightest "light"
  is a mid grey: a lit window, a buoy lamp or a worm copy reads by contrast and shape (a dark
  housing, a halo, rays) rather than by glowing. Once the screens a backdrop sits under stop
  moving, judge on a board whether the ladder's scenes want their tones lifting, and whether a
  single sanctioned accent hue for small lights (a few pixels a scene, inside the accent budget,
  never a hue that already means a state) is worth adding to the rail. Decide on the device,
  not the contact sheet: the panel's x1.75 changes what reads. Diff **S** (taste first).
- **Net-Sea Crossing area art** (shipped mechanically, art pending): the `FLOATING POINT` / `THE
  HARDENED SHELL` storefront motifs. Its twelve mods are drawn, as is the whole `ICON_MOD_*`
  family, so no area owes one. Like the keep, it fights with the shared tier roster and has no malbeasts of
  its own.
- **Napstorrent Moors area art** (shipped mechanically, art pending): the `MOOR-TO-MOOR`
  storefront motif.
- **Castle Rapidscare area art** (shipped mechanically, art pending): the `SPAM & SCRAM` /
  `THE GHOST IN THE MACHINE` storefront motifs.
- **Rarity-tiered, area-themed foods**: per-area food sets across Citrus Circuit / Pirate Bayou /
  Napstorrent with a rarity ramp, where the **best** food carries an effect that fits the area theme
  (Citrus Circuit might trade levels to revert a care mistake; Pirate Bayou the inverse). A
  meaningful new `ICON_ITEM_*` batch plus a mechanic. The permanent once-per-pet payoff such a
  set's best rows would hang off already exists (`core/model/pet_upgrades.h`, six Epic dishes
  today), so what is left here is the per-area rows and their art. Diff **L**.
- **Locomotion poses to match the resting motion.** Every creature declares how it gets around
  (`CreatureDef::locomotion`) and the habitat already moves it that way: a walker ambles along the
  shelf, a swimmer drifts through the box, a flier holds an altitude, and a `Static` row (every egg
  but the jellyfish one) sits exactly where it was put (`core/model/idle_wander.h`).
  The clip the habitat swaps in for as long as the wander is travelling is named `walk` whatever
  the locomotion is, and twelve creatures own one: the four drawn Metamorphic rows, Conkittenate
  and Kalico, and every row `tools/gen_worm_art.py` draws (the Worm line's four movers and the two
  Trojans diverted out of it). Every other mover poses its breathe/blink idle while it travels, so
  a drifting tadpole is a standing tadpole that slides. Wants an extra clip row per mover on the
  existing sheets (swim cycle, step cycle), keyed off the same field: sheet rows, not new
  sprites. Diff **M**.
- **Per-line move-fx assets / silhouette + eye-anchor data**: eye-pixel metadata
  per sprite + the layered gamma-pulse treatment. Largely procedural + data, not flat icons.
- **Branching-roster sprites**: full `SPR_PET_*` sheets for the named alternates once the roster
  naming session lands.
