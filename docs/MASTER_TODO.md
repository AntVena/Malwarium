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

### 1j. Architecture: records, runs and screens

`Game` holds most features' state as its own fields (about a hundred in `game.h`, beside some
870 methods and 45 host interfaces it implements), so every
`game_*.cpp` unit can touch every field and the units are a physical split only. The
CONTRIBUTING section *Where state lives* says where each field goes: a record (`Pet`,
`Operator`, `Settings`), a run, or a screen. These rows move it there, one type at a time.

Every row builds on its own, and the golden walks (`test_golden_walks.cpp`) and a
`tools/screens.sh` render stay byte-identical to before it unless the row says otherwise. Gates read a screen or a run off the type
itself: `Game` exposes each one once, read-only and under the type's name (`archScreen()`,
`itemsMenu()`, `shiboleetMeeting()`; a run in play by pointer, null when there is none:
`wifiEvent()`, `cryptogramRun()`), and keeps no method that only forwards one of its reads. A
read the screen answers through its host (`archPickRowCount()`, `shopStatusLine()`) is a
question to the game and stays, as does one `Game`'s own code or the platform calls.

Gates take the step play takes. A `Game` step that a screen or the walk calls is public under
its own name and a gate calls it (`buyRigUpgrade(row)`, `startShiboleet()`). A gate stages a
record through the record (`liveOperator()`, `livePet()`, and the record's own methods). `Game`
keeps a test seam only for what play cannot reach in test time (a world event, a roll, a clock
a gate cannot wait out), named for what it does, in the one block of `game.h` that says so.

How a screen is cut, as the forty-odd types in `src/core/app/game/` now show:
- The screen holds only what dies with it (cursor, view, scroll, a frozen result, the subject
  of a page), owns its input and its draw, and reaches the game through a narrow `*Host`.
  Every `*Host` extends `ScreenHost` (`game/screen_host.h`: the records, the clocks and the
  moves any screen may use) and adds only what is particular to its screen. A fact a record
  already answers is read off the record, never re-declared on the host.
  The rules stay `Game`'s (or a record's, or a run's): the host adds verbs, never fields.
- `Game::show(Nav)` is the one way a screen comes up. It zeroes what every screen starts at
  zero (the hands-off hold, the dissolve) and asks for the repaint, so a caller cannot forget one.
- A flow that acts on a thing is handed the thing, as `useItem(item, ItemUseFrom)` is. A field
  several steps read implicitly to learn their subject is the shape to look for.
- A slot's L2 list and L3 page are one screen type (`ArcadeScreen`, `ItemsMenu`, `VaultScreen`
  with its reveals). The host's `openDetail` / `closeDetail` / `leaveToCarousel` are the
  shared moves between them.
- A screen with no state of its own is still a type (`WifiScreen`, `PostEncounterScreen`,
  `FeedingScreen`): it owns the input and the draw, and its run or the host holds the rest.
- A cinematic's clock and subject die with it, so they are the screen's (`EvolveScreen`
  holds the successor and hands it to `completeEvolution(to)`).
- Played boards reach the game through one `BoardHost` (`game/board_host.h`: the RULES
  overlay, sounds, heartbeat, the footer) that each board's host extends, and a board's
  host hands it the live run (`liveStacker()`), as `liveFight()` does for combat.
- Lists join the gestures through their `ScreenRow`'s list column (`screenList`), holds
  through its hold column (`screenHold`); the menu tree's two levels answer by the entered
  slot. Lists step with `stepRow`, confirm with `InlineConfirm`.
- A thing on its own clock with a continuation (`StoryRun`) or a lifetime of its own
  (`Shop`) is a run, not a screen. Layout stays out of a run: the reader tells
  `StoryRun::turn` how many rows the window showed.
- What outlives a screen is no screen's, even when only one screen draws it: why the last
  duel ended stays beside the session that writes it. A queue that faces the world (the
  duel outbox, `PvpOutbox`) is a type in its own layer, held beside the entry point that
  feeds it (`LinkPlay`).
- What outgrows a screen or a run, because it goes on whatever screen is up, is a type that
  `Game` hosts: `LinkPlay` (duels and the handshake flag) holds its state, and asks for a
  screen, a save or a log line through `LinkPlayHost`. What the radio has heard needs nothing
  from the game at all, so `Airwaves` lives in `core/net`.
- Pages behind one slot that are never open together share one focus field (`CfgMenu`'s
  `pick_`, seeded as each page opens) instead of a field each.
- A screen header that would clash with an existing name takes `*Menu` (`CfgMenu`, since
  `CfgScreen` names the page) or renames the enum to `*View` (`ArchView`).
- What differs per screen reaches it through its `ScreenRow` (`game_screens.cpp`): a press,
  the draw, the heartbeat step, the A+C chord (null where it means nothing), and a fact the
  tick reads off the screen that is up, as an enum field defaulted to what most screens are
  (`FxSweep`, `Incubation`, `MenuIdle`, `LockoutCrisis`). A guard that lists screens by
  hand is a missing column. Where a level of the menu tree hosts several slots, the row
  says so (`MenuIdle::BySlot`) and the entered slot answers.
- A slot whose pages front different subsystems is a menu over page types (`CfgMenu`
  over `UpdatesPage`, `RadioPages`, `HardwarePages`, ...). Each page type holds its focus
  and is handed a host carrying only its subsystem's verbs; the menu's host extends them
  all, so it can hand each page its own. A page answers a press with the move it asks of
  the menu (`CfgMove`) rather than moving it, and pickers share `pickerPress`.
- Small screens go in batches, one commit each, checked together.

#### Still on `Game`

Most of what `game.h` still declares is one record, run or screen held by value, which is
the shape. A rule that needs only one of those is that type's own: a pet grows itself
(`Pet`), the bracket settles its bouts (`TourneyRun`), the ladder names its next step
(`OperatorWorld`), a fight keeps its pace (`Fight`). What `Game` does with a finished fight
or a walk's event (pay it, log it, save, choose the screen) touches several of them at once
and stays.

`nav_`, `cursor_` and `face_` are the routing `Game` exists to do, and the clocks, the RNG,
the store and the platform probes are its plumbing; they stay.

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
  already exist. Built so far: Citrus Circuit, The Pirate Bayou, Net-Sea Crossing, Napstorrent
  Moors, Castle Rapidscare, The Silk Lode, The DeepWeb Dive, The DarkWeb Crawl, Grid Horizon, Mainframe Row, The
  Line, The CRT Bench, Ground Station, Trace City, The Cipher Hut, The Specimen Hall, The LAN
  Party, Neon Subnet, Paywall Ridge, Zero Day Shrine.
  Beside the six a CREATURE is at home in (`content/content_homes.h`), which are not on the
  authoring list because they belong to a line or a locomotion rather than to the ladder.
  Every one of the twenty-five is an ownable background (`content/content_backgrounds.h`), so a
  new place arrives with a row there and something that earns it. Diff **S**.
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

---

## 3. Size / reviewability watch

Same rule as the `game_*.cpp` units: split *at* ~600 lines, not before, and split by concern
rather than by line count. `combat.cpp` is well past the number and
still ONE concern: it is the turn engine alone.

The `game_*.cpp` units past 600 are `game_render` (one function per screen) and `game_items`
(the ITEMS feature; `applyItemEffects` is a 30-case switch over `ItemEffect::Kind`), both at
the line and both one concern.

**The function rule.** A long function that is an if-chain rather than a switch over a
vocabulary gets split into its named steps.

- **`Combat::mitigate` (80 lines) keeps its locals, and should.** The pierce ladder, the brace
  and the min-1 floor are one negotiation over a single value; splitting them further means
  handing the pieces a struct of each other. If it grows again the split to reach for is
  pierce RESOLUTION (a pure `int -> int` over the three pierce sources), rather than another
  slice off the end. | `combat.cpp`'s `mitigate`. | S, if it is ever needed. | The phase order
  around it is gated (`test_pipeline_*` in `test_combat.cpp`), so a future split has something
  to fail against rather than only a comment to contradict. |
