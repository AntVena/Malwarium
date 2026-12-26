# Malwarium: EXPL Area Content Standard

How one explorable AREA of the EXPL ladder (Citrus Circuit, The Pirate Bayou, …) is
represented, so changing "everything about one area" means finding one folder: the same
role the module rule in `CONTRIBUTING.md` plays for the `game_*.cpp` units and
`src/core/content/CONTENT_STANDARD.md` plays for `content_*.cpp`. Hold new/edited area content to this.

## The shape

One area = one `AreaDef` (`src/core/content/areas/area_defs.h`) = one folder under
`src/core/content/areas/<area_id>/` holding an `area.cpp` that defines it:

```
src/core/content/areas/
  area_defs.h              AreaDef struct + kAreaList/kAreaCount + the area() accessor
  citrus_circuit/area.cpp  one folder per kAreaList entry
  ...
  endless_zone.h           what an endless zone is (not an AreaDef; see below)
  deepweb_dive/, darkweb_crawl/   area.{h,cpp}, one zone each
```

An `AreaDef` row owns, in one place: the area's name/Title, its **`badge`**. The same area in
seven characters, for the walk badge on the idle habitat, which has a status field anchored
beside it (a native gate measures every row against the widest one, so an overrun fails the
suite instead of overprinting on the device). Its engine-drawn
backdrop (`scene`. A `SceneId`, named on the row so art follows identity rather than rung;
`SceneId::None` means the place is not authored yet), its 5 sub-area names, its
5 sub-area bosses (`SubBossDef`. A banner, plus the rounds it is fought as) + area-boss
banner, its signature boss's threat-move rider
(`apexThreatMoveId`), its GUARDIAN (`GuardianDef`. Who watches the place, and the one move
beating it teaches; see *The guardian* below), its storefronts (`shop` and `modShop`, each
an `AreaStorefrontDef`: a name and its listings, each with a restock count and the price
charged), and its mod-loot pool. `expl_screen.cpp` (the EXPL list UI), `boss_roster.cpp`
(boss composition), `loot.cpp` (mod-loot rolls) and `game_shop.cpp` (the shop event)
all read an area through `mal::area(idx)` rather than owning any of this data
themselves.

**A sub-area boss is a round LIST, and most rows leave it empty.** `{"MYDOOM LICH"}` is the
whole row for a boss that is one fight: the empty `rounds` means "one round, named by the
banner", so only a rung that actually wants escorts pays any authoring cost for them. A row
that does want them spells each round's name and its `rung`, a DELTA on that sub-area's own
depth (`0` = the boss at full strength, `-1` = drawn one rung shallower). Escorts are
therefore never a second stat block to keep in step with the boss they guard: they are the
same curve, evaluated a rung back. Rounds run back-to-back with carried Health on the same
plumbing the area boss uses. Name every round to `AREA_NAMING.md §3`: an escort is a name the
player reads.

The AREA boss composes each sub-area's boss **proper** (that banner at its own rung, never
its escorts), so the finale stays exactly `kSubAreasPerArea` rounds however many rounds a
single rung grows.

## What a boss TEACHES

`SubBossDef::teaches` names the moves a boss carries on top of the depth spine
`subBossEnemy` builds, and `AreaDef::areaBossMoveId` does the same for the area banner (on
the gauntlet's final round only, so it costs all five stages). **This list is the only thing
that makes a move reachable.** A drop is drawn from the defeated enemy's kit
(`Game::rollEnemyMoveDrop`), so a move no boss names cannot be earned anywhere in the game:
it is not rare, it is dead, and nothing on the `MoveDef` row says so.
`test_every_generic_move_is_carried` is what holds that line; it also rejects a `teaches` id
that resolves to nothing, which would be the same bug approached from the other end.

**Kit size is the budget, not flash.** `Combat::chooseMove` is uniform over the kit, so each
move added to a boss is a slice of that boss's turns spent doing it, which is why
`kMaxBossTeaches` is 2 and why a kit may hold at most one Defend (a second brace is a boss
bracing half the time instead of fighting; the same gate checks it). Give a boss one move
that is worth beating it for, rather than a grab-bag.

Author moves themselves to `src/core/content/CONTENT_STANDARD.md`; note that several
`MoveDef` fields look generic but carry a LINE's identity (`stackPower*` is Ransomware's,
`stealPowerPct` feeds the Phishing frenzy on any row that sets it): the boss pool's header
comment in `content_moves.cpp` lists what a generic row may safely use.

**One `area.cpp` per area is enough**: each area's data is a few dozen lines. If one area's
file grows past the point of comfortable skimming (the same ~600-line instinct as the
`game_*.cpp` module rule), split it by concern INSIDE that same folder (e.g.
`pirate_bayou/bosses.cpp`, `pirate_bayou/shop.cpp`) rather than inventing a different
per-area layout: don't pre-split ahead of actual growth.

## The guardian

Every area names one `GuardianDef`: the thing that has been watching its networks the whole
time. It is **not a rung of the ladder**. It is met on the WALK, when the radio has no new
sighting to hand the pet (`game_net.cpp` routes there on a dry queue), and what happens next is
the SHIBOLEET: it speaks the Cant, and grades its welcome on how much of that the pet can read
(`game_shiboleet.cpp`, `core/model/cant.h`). So a guardian has no sub-area, no clear flag, and
no place in the EXPL list.

The row carries **only what is that guardian's own**. Its banner, what beating it teaches, and
its VOICE:

```
{"THE LONG SEEDER",
 {"ratio_debt"},
 // lines[]: how it MEETS a pet, one rolled per encounter
 {{"YOU ARE LATE. THEY WERE ALL LATE.", "IT HAS WAITED SO LONG."},
  {"I STILL HAVE EVERY FILE. ASK ME.",  "IT HOLDS OUT NOTHING."},
  {"STAY. THE OTHERS DID NOT STAY.",    "IT HOPES YOU WILL STAY."}},
 // outcomes[]: how it TAKES what the pet did (pleased, displeased, affront, boon)
 {{"THEN THE SWARM IS NOT DEAD.", "IT SEEDS TO YOU AT LAST."},
  {"YOU LEECH LIKE ALL OF THEM.", "YOUR RATIO IS NOTED."},
  {"I DO NOT SEED TO STRANGERS.", "IT CHOKES THE STREAM OFF."},
  {"SIT. THE TRANSFER IS SLOW.",  "IT SHARES WHAT IT KEPT."}}},
```

**Each `GuardianLine` is one moment said twice**, and the pair is the whole mechanism. `cant` is
what it SAYS, enciphered with the same mapping as the riddle: gibberish to a pet with no sigils,
plain speech to a fluent one. `seen` is what the pet OBSERVES, always in plain words, because you
can read a body without sharing a language.

So a player who cannot read a word of the Cant is not staring at nothing: they can see the thing
is waiting, or blocking the way, or offering something that is not there. As sigils come in the
words arrive underneath a gesture they already understood, which is how anyone picks up a language
nobody sat them down to teach.

**`outcomes` is the same pair for how the meeting ENDED**, one per `GuardianOutcome` and in that
order: **pleased** (the riddle was answered), **displeased** (answered wrong, or not at all),
**affront** (it would not ask an illiterate pet in the first place), **boon** (fluent enough that
the two talked). It is drawn on the VERDICT screen that closes every meeting, and it is
what makes a lost riddle legible: the fight that follows is something the guardian *did* about the
answer, and without a row here it arrives as a boss with no stated cause. Write all four in the
guardian's own register: a guardian that grades everything as a ratio should be grading a ratio
in all four.

Budget, held by `test_every_guardian_speaks_and_fits_the_panel`: `seen` is **one** panel line and
`cant` is at most **two**. A stage direction that runs long stops being a glance and starts
competing with the riddle, which is the thing the player is meant to be reading. No line may be
shared between two guardians, or between a guardian's `lines` and its `outcomes`: each
guardian has to sound like its own thing. Both arrays are held to
the same budget, since the hail and the verdict draw the pair in the same places.

**A guardian has no sprite row, and never will.** It is drawn as a flock (`FX_SWARM`,
`core/render/swarm.h`) on the meeting screens and in its own fight alike, so authoring one costs
the lines above and no art at all: what tells guardians apart is their voice, not a
sheet each. `GuardianDef` therefore names no asset, and adding an area does not add a drawing.

How far it out-classes the area is the SAME step for every area (`kGuardianHealthBonusPct` and
friends, `tunables.h`) and stays cross-cutting for the reason the section below gives. It is
built on the shared boss spine at **the rung the pet is standing on**, not the area's deepest
(`boss_roster.cpp`'s `guardianEnemy`): a guardian met on a first sub-area would otherwise be
a wall nothing at that depth could have built for, and losing ends the run like any wild.

Two rules the gates hold:

- **It never carries the area's `apexThreatMoveId`.** That rider is the signature boss's tell and
  the only way to earn it; a second carrier would hand it out on the walk.
- **Each guardian's taught move is unique to it**: no other boss or wild names it. A guardian
  move with a second carrier would duplicate another rung's prize.
  `test_every_area_has_a_guardian_with_its_own_move` is the check.

Guardian moves live in their own family in `content_moves.cpp`, and the family is DENIAL: a
malbeast hurts you, a guardian *rules against* you. Each spends its budget on the rider (a stun,
a pierce, a stripped guard), and keeps raw power modest.

## The story

An area also owns **what it MEANS**. Its `story` row (`AreaStoryDef`,
`src/core/content/story.h`), four chapters fired by the walk at the four beats it reaches in
a zone:

| Beat | Fires | What it is for |
|---|---|---|
| `AreaIntro` | the FIRST wild encounter in this zone | arriving somewhere: what the pet is looking at, and why it is here |
| `BossIntro` | the area GAUNTLET, opened and not yet fought | the confrontation named |
| `BossOutro` | that gauntlet won | the fight's own aftermath |
| `AreaOutro` | straight after `BossOutro` | ...and the place closing behind the pet |

The last two are two chapters rather than one because they are two subjects: what was just
beaten, and what the operator takes away from this water. They are read back to back as one
sitting, so an area that only wants one leaves the other unauthored.

**A chapter is a run of PANELS, and a panel is a heading and its prose**: the same
`ProseRow` shape every flowed page on the device is built from (`core/ui/prose_page.h`), so
the flow decides where the screen breaks fall and an author writes paragraphs rather than
pixels. Each panel's text is held to `EffectText::kMaxProse` like every other authored string
here, and `test_story_chapters_fit_their_page` fails a panel that reaches the cap instead of
letting its tail disappear.

**Every chapter carries a `wire`**: a small number, 1-based, unique across the game and never
reused. It is the bit that chapter occupies in the persisted read-set (`save.h` v65), which is
what makes a chapter fire ONCE per device and what lets the ladder be reordered or spliced
without a migration. Give a new zone the next free block; the same gate fails a duplicate.

**Unauthored is a legitimate state.** A zeroed `AreaStoryDef` (or a zeroed chapter inside one)
reads as "this zone has nothing to say yet" and fires nothing, which is what lets the
areas be written one at a time without a half-finished one interrupting a walk. The two
endless zones (`deepweb_dive`, `darkweb_crawl`) carry their own `kStory*` blocks for the same
reason everything else about them is declared by hand: they have no `AreaDef` row.

Whatever fires lands in the **CHAPTERS archive** (EXPL's own category), which lists what has
been shown and nothing else, so it can spoil nothing, and a chapter an auto-progress walk
paged through while nobody was watching is still there to read.

## Adding a new area

1. Make a folder `src/core/content/areas/<id>/` with an `area.cpp` defining
   `const AreaDef kArea<Name> = {...};` (see any existing area.cpp for the field order).
   Write the `badge`. No rule cuts every name well, which is why the field is authored:
   `CITRUS CIRCUIT` keeps its first word, `THE PIRATE BAYOU` its last, and
   `NAPSTORRENT MOORS` has no first word that fits at all.
   That includes its `guardian` row and the one move it teaches: see *The guardian* above; a
   new move needs a row in `content_moves.cpp`'s guardian family, or the reachability gate
   fails it.
2. Declare `extern const AreaDef kArea<Name>;` and add one entry to `kAreaList[]` in
   `area_defs.h`, at the ladder position the new area unlocks at.
3. That's it for identity/content. `kAreaCount`, `kExplSectors` (expl_rows.h),
   `kModPowerTiers`, the area's difficulty (`areaTier`), and every fixed-size save-flag
   array on the Operator record (`OperatorWorld::sectorCleared`, …) all follow
   automatically: there is no second count anywhere to remember to bump.
4. Add art (`ICON_SECTOR_<AREA_ID>`, `assets/ASSET_MANIFEST.md` §J): the row's `id`
   finds the glyph, so there is no field to fill in. Then check the naming rules before claiming a brand: `AREA_NAMING.md`.
5. Author its four `story` chapters (see *The story* above), or leave the row zeroed and
   come back to it: an unauthored zone fires nothing. A written one needs its own
   block of `wire` numbers, which the native gate checks are unique.
6. Author the backdrop as a `SceneId` and a file under `src/core/render/scenes/`, not a
   sheet. A place is ~60 lines of palette-anchored tables against a `SceneGround`, so it
   costs no flash, reskins with a theme, and cannot out-shout the text drawn over it
   (`src/core/render/RENDER_PIPELINE.md`). Name it in the row's `scene` field. Leaving it
   `SceneId::None` is a legitimate half-step: the area keeps the plain `paper` field.

### If it lands anywhere but the END of the list

Appending is free. **Splicing into the middle is not**, because two things are keyed by
ladder POSITION rather than by area id, and both go wrong silently:

- **Every persisted EXPL flag.** `sectorCleared`, `bossUnlocked`, `subCleared`,
  `subBossUnlocked`, `titlesUnlocked` and `equippedTitle` are all indexed by
  rung, so an existing save's progress would shift onto the wrong areas: handing the
  player the new area pre-cleared and taking back the deepest one they beat. Bump
  `kSaveVersion` and add one row to `ladderInserts` (`core/model/save.h`) **in the same
  commit**; the codec then opens a blank rung and everything downstream reads a migrated
  save as if it had always had one.
- **Each mod's `powerTier`** (`content_mods.cpp`). A rank is a ladder depth spelled out on
  the row, so every mod authored at or below the seam moves up one rank. The native gate
  catches this (it checks each mod's rank against the shallowest pool that drops it),
  but it is an edit to make, not something that follows.

The sector ART family is not affected: `ICON_SECTOR_*` is keyed by the area's own `id`,
and the backdrop is an enum named on `AreaDef::scene`,
so a splice moves an area's rung without moving its picture. See the note under
`ASSET_MANIFEST.md` §J.

There is deliberately no separate "area count" constant to hand-maintain anywhere else:
`kAreaCount` is `sizeof(kAreaList)/sizeof(kAreaList[0])`, so an area that isn't in the list
doesn't exist yet (inert, not silently broken) rather than being clamped into cloning
another area's content.

## What stays OUT of an AreaDef (cross-cutting, not per-area)

Per `src/core/content/CONTENT_STANDARD.md` rule 2: a magnitude used by every area stays a shared
tunable, not a per-row duplicate. Boss Health/speed scaling
(`kSubBossHealthBase/Step`/`kSubBossSpeedBase`), the mod rarity-drop-weight ladder
(`kModRarityWeight`), and the wild sub-area ramp (`kWildClimbLastPct` and the spread beside it, `enemy_scaling.cpp`'s
`applyWildSubAreaRamp`), and the level band every ladder enemy sits in (`kBand*`,
`applyLevelBand`) all read the SAME formula for every area, keyed only by that area's
own `tier`/index: they live in `tunables.h`/`enemy_scaling.cpp` and are not duplicated per area.
The wild-malbeast tier roster (`wild_roster.cpp`'s `wildMalbeast`) is similarly TIER-keyed, not
per-area, and stays central, including each creature's own signature move, which rides every
rung in every area. An area states WHERE a fight is happening through its own wild pair; what
the creature is stays the roster's to say.

An area's difficulty tier is **not on the row at all**: `areaTier(idx)` derives it from
ladder position (`area_defs.h`), and `boss_roster.cpp`'s boss composition and the EXPL list both
read that one function. Order is the sole statement of depth: reorder `kAreaList[]`, or
splice an area into the middle of it, and every enemy above the seam re-scales to its new
depth with nothing to re-tune. An authored `tier` field would restate the same fact, and the
two would disagree the first time the ladder moved, which is exactly what inserting an area
does.

The corollary is that **an area's own `area.cpp` must not name its ladder position or tier**,
in a comment or anywhere else: that is the one fact about an area which its file does not own.

## Shop stock and price

Each area owns two storefronts, `AreaDef::shop` (items) and `AreaDef::modShop` (mods), both
`AreaStorefrontDef`: a name and that area's own array of `ShopListingDef` rows. A row carries
its `id`, its per-visit `stock`, its `bitsPrice` and up to `kMaxShopCostItems` extra item
`costs`. Changing one area's stock or price is a one-line edit on that area's own `area.cpp`.
`stock` is written as the shared `kShopStock` default (`tunables.h`) because every shop
restocks the same count; an area that needs a different count writes its own literal.

`ShopListingDef::bitsPrice` and `costs` are what a player actually PAYS at that shop: read by
`Shop` (`core/model/shop.h`) and drawn by `drawShop` (`storefront_screen.cpp`). This is a
separate number from `ItemDef::bitsPrice` (`defs.h`), the item's own reference price: the
'Pedia's listed price, and the generic "is this item shop-sellable at all" signal. The two
can diverge on purpose, and no rule keeps them equal.

## An endless zone is an EndlessZoneDef

The DeepWeb Dive and the DarkWeb Crawl have no sub-area ladder, no boss and no shop, so an
`AreaDef` doesn't fit them. Each is a row of its own type, `EndlessZoneDef`
(`areas/endless_zone.h`): its names, scene, unlock, wilds, depth curve, payouts, gear, pools
and chapter. The walk, the fight builder, the payouts, the story archive and the EXPL list
read the row and never ask which zone it is, so a difference between two zones is a field.
The numbers that were measured keep their reasoning in the zone's own `area.h`, not in the
cross-cutting `tunables.h`, following the same "single-entity magnitude lives on that
entity" rule as an AreaDef.

To add one: a folder with its row, an entry on the **end** of `kEndlessZones` (its place is
its sector past the ladder), and a save field for its best depth in `Pet::stored`/`thawed`,
since `Pet::bestDepth` holds one per zone.

Its **depth gear is its own**. Four items that start a run deep and two that multiply the depth
of a win, each naming the zone it arms (`ItemEffect::zone`), and all of them on the row's
`gearLoot`, the only place they drop. The row's `gear` words are what the prep screen and the
effect labels call them.

Its **wilds are mostly nameless**. The zone keeps three lists, and each meeting draws one entry
from each: a body (`EndlessBody`: a sheet, a noun, a shape and the streak it starts turning up
at), a word, and a stray signature move. "Socket" and "Drifter" make a Socket Drifter carrying
any of the strays. Growing the pile is one new entry on any list.

- **The word is tech and the noun is the place**, as in Kernel Leviathan: big, and under water.
  The Dive's nouns are sea things and the Crawl's are things that hunt at night. The noun has to
  be true of the sheet, and the two together have to fit 16 characters.
- **A stray's words describe the move**, never a body, since any body may carry it.
- `test_wild_bodies_are_the_frame_reshaped` holds a new body to the tier-3 frame, so it cannot
  move the zone's depth curve.
- A nameless wild leaves no 'Pedia mark and counts for no achievement. The few with an entry of
  their own are `wildIds`, rows of `kWildRoster` like any area's pair.

The rest of an endless enemy is **rolled rather than authored**. It
takes a body from those lists and gets everything else from depth: a BUDGET of stat
points spent at random across the same four stats a pet levels (`applyEndlessScale`), and a
KIT drawn from the depth's move rung (`deepWebMoveIds`). Two rules constrain that, and both
exist to protect something outside the dive:

- **Boss signatures are gated to `kDeepWebBossMoveDepth`.** A boss is meant to be the first
  place its move is ever seen; a zone handing the same move out early would retire the hunt
  the whole roster is built around.
- **A rolled enemy answers to the player's own curves**. `levelDefenseRating` and the
  Defence curve (`defendedDamage`), so the dive can never field a wall the player could not
  have built.

Rung pacing is authored per depth rather than derived from the zone's log curve, because
what a rung does to a fight is not proportional to what a stat point does. That is measured,
not assumed; the numbers and the reason are on `kDeepWebMoveRungDepths`.

## Why areas aren't a `ContentSource`

Creatures/items/mods/moves are registry-mediated, addressed by string id
(`ContentSource`/`ContentRegistry`, `content_source.h`): a shape built for a future
SD-card override (`docs/ORIENTATION.md`). Areas stay a parallel, simpler compiled-in
pattern instead of joining that registry, because every area call site is INDEX-based (area
0..N-1, matching the save-flag arrays), not an id-string lookup: converting the calling
convention everywhere for no behavioral gain isn't warranted while nothing consumes areas by
id. Promoting `AreaDef`/`kAreaList` into a `ContentSource` virtual later (for the
SD-served-zone story) is a small additive step from this shape: one new virtual method, one
`EmbeddedContent` override returning the existing list, not a rewrite of this doc's pattern.
