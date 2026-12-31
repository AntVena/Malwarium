# Malwarium: Orientation (the cross-cutting picture)

The parts of the system that belong to no single folder: what the game is, how the repo is laid
out, the stack, the shape of the carousel, the care/evolution model, and the radio design. Anything
that *does* have an owning folder lives there instead, and this file points at it.

---

## What it is

A whimsical, hacker-themed virtual pet on custom ESP32-S3 hardware, drawn from infosec and demoscene
culture. It is its own thing rather than a take on an older virtual pet, so a rule from one of those
is not a rule here: a pet does not grow old, weaken or die of its years. The tone is lighthearted
and punny: it celebrates hacker curiosity without stress or hostility.

**Premise:** running Malwarium, a skilled hacker can safely venture into the 'net and turn wild
**malbeasts** into mastered **petware**. The device is the containment habitat: a vivarium for
malware, where specimens are raised and curated. You tame by *raising*, never by capturing.

| Term | Meaning |
|---|---|
| **Malwarium** | the system / device / habitat itself (proper noun) |
| **malbeast** | a wild, unmastered creature encountered in the 'net |
| **petware** | a tamed creature: the player's raised pet |
| **the 'net** | the explorable world |

Use these consistently across UI, assets and the 'Pedia.

---

## Status

The render pipeline, every carousel slot, all four life stages, combat, persistence and
the radio (Wi-Fi sensing, audit capture, crews, ESP-NOW discovery and duels) are built. The
Red/Blue archetype layer (*Radio, sensing and pet-to-pet*) is the open piece of the design. Open work: `docs/MASTER_TODO.md`.

---

## Where everything lives

```
malwarium/
├── CONTRIBUTING.md      ← constraints, standards routing, the gates (read first)
├── README.md            ← the player on-ramp: build one, flash it, play
├── assets/              ← FINAL art + PAL_CORE.json: this directory IS the atlas
│   ├── README.md           the atlas rules + when to read which art doc
│   ├── ASSET_MANIFEST.md · VISUAL_LANGUAGE.md · CREATURE_VISUAL_RULES.md
│   └── _attic/             drawn but consumerless art (untracked, uncompiled)
├── docs/                ← the cross-cutting docs
│   ├── ORIENTATION.md      this file
│   ├── MASTER_TODO.md      the ONE board of open work
│   ├── TEST_STRATEGY.md    test tiers + the two release gates
│   ├── COMMENT_STANDARD.md how to write a comment that won't rot
│   └── MAINTENANCE.md      the recurring self-review pile
├── include/             ← config.h (the verified pinout) · tunables.h (cross-cutting balance)
├── src/core/app/        ← the engine spine: Game, split across game/game_*.cpp, and the screens
│                          and runs it holds + their README
├── src/core/audio/      ← the sound vocabulary
├── src/core/content/    ← content tables, one file per type + their standards & naming docs
│   └── areas/              one folder per EXPL area
├── src/core/device/     ← platform.h (the interface each target implements) + the status it reports
├── src/core/model/      ← save codec, combat model
├── src/core/net/        ← audit capture, peer ledger, update manifest, tar reader
├── src/core/render/     ← framebuffer, sprites, effects, FONT_UI + RENDER_PIPELINE.md
├── src/core/ui/         ← the shipped screens, on layout.h's grid
├── src/platform/esp32/  ← drivers, radio arbiter, AP server + HARDWARE.md
├── src/platform/        ← beside it: host/ (the SDL preview) · web/ (the browser demo)
├── test/test_native/    ← the native gates
├── tools/               ← gen_assets.py, gen_font.py (by hand), gen_pedia_data.py,
│                          check_*.py (the gates that are not C++), make_web_tar.py, screens.sh,
│                          host helpers
│   └── web_debug/          the engine's inspector page: a clock to stop and step, any
│                           gesture on any creature (build_web.sh --debug fills it)
├── .github/workflows/   ← gates (every push) · release-merge (a session's release → main) · publish (→ GitHub Pages)
├── pages/               ← the publish host's own pages: a landing page + the USB flasher
└── web/                 ← the SD-served 'Pedia bundle
```

**A shipped screen's contract is the screen.** `src/core/app/game/` (input) and `src/core/ui/`
(drawing) are the truth about how a screen behaves; there is no parallel document to keep in sync.
What *is* documented is the system a new screen is authored against: the visual language, the asset
manifest, this file.

---

## Firmware stack

- **Build:** PlatformIO + Arduino-ESP32, C++17. Per-board envs in one `platformio.ini`; the normal
  cycle builds `waveshare_s3_154` plus the native gates.
- **Display:** **LovyanGFX**. The game draws into its own RGB565 framebuffer, and the driver
  DMA-pushes the active region with `pushImage` (`display_esp32.h`). Arduino_GFX / TFT_eSPI are fallbacks; LVGL
  is overkill for pixel art. The render model itself: `src/core/render/RENDER_PIPELINE.md`.
- **SD:** `SD_MMC` 4-bit SDIO. The slot is not wired for SPI-SD.
- **Audio:** I2S (ES8311 + NS4150B), `config.h`-gated so a codec-less board still compiles.
- **Board:** `src/platform/esp32/HARDWARE.md`; the pinout itself is `include/config.h`.
- **Tests:** three tiers + two release gates. `docs/TEST_STRATEGY.md`.

Don't re-litigate these without a concrete reason.

---

## The carousel

The menu is hidden during idle play; A or C summons it at slot 1, and `kAutoDefocusMs` of
inactivity hides it again. A advances the cursor, C reverses it (or exits a submenu). Slots are assigned by
click-distance, so the most-used categories are the cheapest to reach.

The resting shelf is also the pet's voice: a slot that fixes a vital out of its OK zone.
ITEMS for Hunger, MAINT for Fragmentation (or a Replication Ghost), GAMES for Happiness.
Stays undimmed with a **"!"** in its gutter, blinking in the Critical band
(`Game::careAttention`, `src/core/app/game/game_onboard.cpp`). It points at the remedy
rather than the readout, so a player who has never opened STAT still knows where to go.
**CFG → DEVICE → CARE ALERTS** switches the marks off; it and UI MODE are device-level
preferences in the save (v67), kept through a reboot, a pet's death and an update.
**SOUND** and **VOLUME** beside them (v68) are the same kind: SOUND is OFF until the
operator picks ALL (key clicks, jingles, combat hits, arcade scoring cues, care alerts) or
ALERTS ONLY (the Lockout and FAILING beeps alone). A hands-off explore fight plays its start
and knockout but never a per-swing cue, and the walk's A+C **SOUND** row mutes even those
for the walk alone (v71), leaving alerts and everything off the walk untouched. The
vocabulary is `src/core/audio/sound.h`; a care alert also wakes the panel on the board
(`src/platform/esp32/audio_esp32.h`).

```
[TOP TRACK]     [1 STAT] [2 ITEMS] [3 GAMES] [4 EXPL]
                     [ VIRTUAL PET CANVAS ]
[BOTTOM TRACK]  [5 MAINT] [6 MODS] [7 ARCH] [8 CFG]
```

| Slot | Distance | Category | Holds |
|---|---|---|---|
| 1 STAT | 0 (summon) | Status | vitals, care pips, the last few Hacker-Log events |
| 2 ITEMS | 1 fwd | Consumables | inventory browser + item detail |
| 3 GAMES | 2 fwd | Arcade | the minigames, replayable for Bits + Happiness |
| 4 EXPL | 3 fwd | Explore | the area ladder, walk mode, events |
| 5 MAINT | 4 either | Maintenance | Defrag, AV scan |
| 6 MODS | 3 back | Loadout | the MODS/MOVES/PRACTISE hub: hardware equips, move slots, Sim-Battle |
| 7 ARCH | 2 back | Archive | the pet rack + records, Deploy, the SELL counter |
| 8 CFG | 1 back | Config | system info, HackerTag, title, device, radio, updates |

**A+C on the top-level carousel flips to the parallel Hacker face** (PROFILE / CREW / SHOP / VAULT /
MERGE HUB / PEERS / LINK), which is where device-level identity and radio social features live,
except while explore-mode is running, where the chord opens that walk's control overlay instead.
That overlay is a cursor list, like combat's Exploit picker: the chord is the way in, and plain
A/B/C drive it from there. Its rows are NETWORK PING · SHORTCUT · **AUTO-PROGRESS** · SINKHOLES ·
SOUND · STOP EXPLORE. Auto-progress steps the area ladder by itself, positionally, so a finished
ladder keeps rotating instead of stopping at the frontier. The EXPL globe on the carousel turns
while it's armed, and on a re-farmed (already cleared) rung the walk badge counts the wins down to
the next one: the Bandwidth pool that slot otherwise shows is already on the status line under it.
The overlay's footer carries **XP / WIN**: what a wild win on the armed rung actually pays as a
percentage of the flat base, level-difference curve and live bonuses folded in, which is what says a
rung has been outgrown.

**EXPL opens on an ACTIVITY PICKER, not on the ladder** (`ExplCat`, `core/ui/ui_state.h`).
There are four kinds of thing to do behind that slot and a single flat list of them puts the
last one as many presses from the entry as the list is long, which only grows. So the top
level is four rows, each one press deep:

| Row | Behind it |
|---|---|
| **STORY** | the area ladder: one row per area, then that area's gauntlet and its five sub-areas |
| **ENDLESS** | the **DeepWeb Dive** (the mid-game farm, opened at Net-Sea Crossing) and the **DARKWEB CRAWL** (the end of the map), where enemies scale to the pet and the win streak *is* the depth |
| **ARENA** | **ROCK THE DOCK**, the bracket: no list of its own, so B draws one outright |
| **CHAPTERS** | the STORY archive: every chapter the walk has fired, to reread |

A locked category is a `??????` the cursor skips, exactly as a locked zone row is, and
**a running walk still resumes where it left off**: opening EXPL mid-walk lands on the armed
sub-area or the armed endless zone, so the picker costs the common case nothing.

**The STORY is the journey the ladder alone cannot state.** Each zone owns four chapters
(`AreaStoryDef`, `src/core/content/story.h`, authored in that area's own `area.cpp`) fired by
the walk itself: arriving in a zone, opening its gauntlet, taking it, and leaving. A chapter
is a run of heading-plus-prose PANELS flowed through the same page STAT and the arena briefing
use; **B turns the page and C skips the chapter**, and a panel the reader leaves alone turns
itself over after `kStoryPanelMs`, which is what lets a chapter fire on a hands-off
auto-progress walk without stopping an unattended device. A thin rule above the hint band is
the countdown, so a page that is about to move says so. A chapter is spent once per DEVICE
(a persisted bitset over `StoryChapterDef::wire`, save v65) and everything spent lands in
CHAPTERS, which is how a chapter an auto-progress walk paged through is read afterwards.

ROCK THE DOCK is an eight-operator single-
elimination bracket held in The Pirate Bayou and opened by reaching that water. Its screen is one
Nav with three reads: the BRACKET (the field, who is left, who is next), a **SCOUT** sheet on
hold-B showing any entrant's whole kit, and a paged **BRIEFING** on the A+C chord, which is the
only thing that tells an operator what an arena bout even is. Both readers flow through the shared
name-plus-prose page (`core/ui/prose_page.h`), and the scout sheet is STAT's LOADOUT page
pointed at somebody else's pet, so a rival's moves are described in the move's own words: with
that pet's own drawing beside the caption, since an opponent you can only read is one you have to
imagine.

The bracket is drawn as a **tree that empties**: the ties run in a gutter beside the names, a
round to a column, and a knocked-out entrant collapses from a row to a struck stub. The height
that frees up is what stands the next opponent (a real creature cell at 1/1, on a drawn harbour)
at the foot of the field, beside what it is, what Exploit it carries and the health it fires that
Exploit at. So the screen tightens as the draw does, and the layout is
`core/ui/tourney_screen.h`.

The arena is the one place the pet fights **petware** rather than malbeasts: each entrant is a creature off the
hatchable roster at any level in the bracket's **weight class** (`kWeightClasses`: LIGHT, MIDDLE,
HEAVY, by the pet's level as it is drawn), carrying a rolled move kit (line-exclusive
moves stay inside their line), rolled mods it is high enough to equip, the per-level stat points a
raise would have bought it, and a **crew Exploit it fires on its own** at a rolled Health trigger.
Both sides get Exploits, which is what a linked duel cannot offer: there the picker would pause
one device and not the other, so a duel grants none, and the arena is where a full pet-vs-pet
fight with the meta layer live can be played. The matches the operator is not in are
resolved by stepping the same engine headlessly, so the bracket is climbed rather than sorted, and
the whole run persists as **one seed plus a survivor bitmask**: every entrant, and the class, is
derived from it. Stakes are Safe. Reaching the final teaches the pet a dock move and the title pays
the purse, a dock mod in it; a loss ends the run, which is the only thing at risk.

A rival is **somebody else's pet and not a match for yours**, as in a duel with a stranger. So a
class is wide, and never narrowed to put rivals near the pet's level: it only rules out the pairing
nobody could win. The dock's prizes are found nowhere else and read what only a pet brings to a
fight: its mods, its line passive, what its line builds, the move it just cast. A malbeast has next
to none of that, so they are gear for the arena and for a LINK duel without a word about where they
may be worn, and a new one has to be built the same way. The run belongs to the pet that entered it,
so changing pets, by laying an egg or by deploying one from the rack, ends it too; both confirms
say so while a bracket is in play.

Opponents having real loadouts is also what pushed the **mid-combat panel** to two pages
(`kCombatStatPages`). B CYCLES it (closed → VS → KIT → closed), because it answers two questions
and neither fits beside the other: what is happening to these two right now (the live leans,
absorbs and afflictions) and what they can DO (each side's equipped kit, and the Exploit a rival is
carrying but has not fired). The VS readout is a GRID rather than two lists (`combatVsGrid`,
`core/ui/combat_readout.h`): one row per thing a fight can be decided by, carrying each fighter's
value for it, and a row appears only when at least one side has it. So a fight with a shield, a
brace, a ransom bill, traps, a rot and a stun all live reports every one of them inside the panel's
24 characters, where two lists cost a row each and overran the box.

---

## The care model

Four stats per pet: **Hunger** (depletes; reaching zero triggers Lockout. The player-facing gauge is labelled **FED**, since the number counts fullness), **Fragmentation** (corruption;
drives the glitch passes), **Happiness**, and **Stage**. Balance numbers are named constants in
`include/tunables.h`: test against the constants, never a hard-coded number.

**Care mistakes run on a 5-step budget**, surfaced only in STAT:

| Mistakes | Meaning |
|---|---|
| 0–2 | **Good branch**: defensive/utility Daemons |
| 3–4 | **Bad branch**: aggressive Daemons. A risk/reward trade, *not* a penalty: higher combat strength, higher Fragmentation-gain multiplier. A glass cannon. |
| 5 | **Dying**: `kCsfDyingGraceMs` of powered-on time to recover it before Critical System Failure |

**Lockout.** Hunger reaching zero takes over the UI with a flashing countdown; the player resolves it by
feeding or by spending Bits. Doing so in time costs no mistake, and letting it run out costs one:
going hungry is one slip, so it is charged once. The board's screen stays lit for the whole
countdown, sound on or off. A full pet left switched on and never fed fails about 40 hours in.

**Bond rewards raising over farming.** Each pet carries a Bond score that adds to every XP award,
built from three sources each capped at +100%: +1% per meal given below full, +0.5% per arcade
game, and +0.01% per XP won in a fight. Passive farming, Sinkholes and Wi-Fi finds build none of
it. Bond never resets: evolution keeps it and the ARCH rack freezes it with the pet
(`core/model/pet_upgrades.h`). STAT's BOND page, second after VITALS, shows the total and a bar
per source.

**B on the home screen is a hand on the pet**, and the pet answers with how it is: a heart, or what
is wrong. At +25% Bond it does its line's trick when asked (`Game::petIt`), so raising one well buys
something you can see and not only faster XP. Petting itself pays nothing, not even Happiness: a
reward for a free press would turn it into a chore.

**Each stage lasts longer than the one before it**, and asks for the same care throughout: egg →
Process under an hour, Process → Script 16h, Script → Daemon 32h (`kEvolve*Ms`). So a clean raise
reaches the final form in about 48 hours. Each stage also **unlocks combat move slots**, which is
the mechanical reward for raising well.

**Pets do not age.** Growing older never harms one or makes it harder to keep: a Daemon asks for the
same care on its hundredth day as on its first. The mistake budget governs which branch it takes and
when dying triggers.

**Hatching** is per-line: each family's `EggLineDef::hatchGame` picks the minigame, and every one of
them is played once, the instant the egg is laid. Ransomware plays **Disk Decryption**, a five-colour
code board where cracking the key halves the incubation clock; Phishing plays the **Clutch Pick**, a
game of nerve where only the live egg animates among identical decoys; the Worm plays the
**Isolation Protocol**, which eats the clock a byte at a time; the Metamorphic line plays the
**CHROMATOPHORE**, where three buttons wear three colours and the egg has to be wearing the water
when the sweep arrives. None of them can lose you the pet: a bad run costs only the bonus. In the
last stretch of any incubation the Exploit chord then cracks the shell on demand, so an egg never
hatches off-screen. Every one of them is replayable, off its stakes, in the GAMES arcade.

**PORT KNOCK** is the arcade's own: the daemon knocks a sequence on three ports, the player knocks
it back, and each one repeated makes the next a knock longer. An answer has no clock on it, because
every other board is timing or deduction and somebody's hands are slower than their head.

**Nobody is beside a new player, so the device teaches.** The first egg of each line lays
onto its board paused under that engine's RULES page, led by what the egg stakes; the idle
habitat says PRESS A FOR MENU until the carousel has been summoned once; the first summon
while a need's "!" is up opens a **care card** saying why and what fixes it (one per need);
and the first walk armed from EXPL opens a card on how the walk and its fights work, before
it runs hands-off. All are one-time **tips**, a player-level persisted set (`Tip`,
save v66, `src/core/app/game/game_onboard.cpp`), so a new egg does not re-teach them. The
`Hatched` start seam counts them as seen, as a pre-v66 save does. Errors get cards too:
the first one, and the fourth (one short of failing, when STAT also takes an urgent "!").
The first cache held gets one that teaches the A+C way to the VAULT. Every card a
device has shown can be read again from **CFG → DEVICE → TIPS**. And because most of
what goes wrong happens while nobody is holding it, the first press after `kAwayDigestMs`
of quiet opens **WHILE YOU WERE AWAY** (Lockouts fired and missed, errors charged, fights,
caches, a hatch or an evolution), when, and only when, any of it happened.

Rosters, evolution routing and per-stage flavour are data on `CreatureDef` rows, one folder per
evolution line under `src/core/content/creatures/`, not a table in a doc.

---

## Currency

**Bits.** Starting balance 100 (`kStartBits`). Sinks: area shops, the Rig Shop's upgrades and
services, a defrag, and a Lockout's demand. Earned from combat (Sim-Battle too), loot, caches, the
arcade, the Decryptogram, Hacker Rank and selling a Daemon.

The combat payout scales to the opponent's stage-rank **R** (Process 2, Script 3, Daemon 4: a Boot
Sector is never fought). A normal opponent pays a random integer in **[R, R²]**; a **boss** rolls
that range **R times and sums**; a **gauntlet** accrues and pays one lump at the end.

**The arcade pays for a run that was played, won or lost.** Quitting FIREWALL with drops still in
hand pays no Bits, happiness or bond and is not counted. Otherwise starting and quitting would earn
more than any fight.

**A harder dial pays more, and only for playing well.** Every run pays 32 Bits flat. The skill half
is 32 on EASY, 48 on MEDIUM and 64 on HARD, because the win line is the same on all three: at one
price, EASY was the right answer for everybody.

**One cabinet is HOT.** Winning it pays a cache (Common on EASY, Uncommon on MEDIUM, Rare on HARD)
and moves the mark to another cabinet. It is the arcade's answer to EXPLORE, which gives a pet left
walking a cache every couple of minutes. The mark waits until it is won, so nobody is punished for a
day away, and it never stays put, so the player who only knows one board has a reason to learn the
next.

**EXPLORE is what the pet does while you are away. Everything else is what you do together.** A
walk needs nobody, so its screen dims and goes dark after a while and the pet walks on; a mode that
wants the player there has to give the pet something walking cannot. For the arcade that is
Happiness. A win also finds one treat, a food or ingredient that lifts Happiness
(`kArcadeTreatPool`), and food lifts it less than a few games do, since food is mostly found
walking.

**Each pet has a favourite cabinet**, rolled for it like its favourite dish and found by playing it:
+5 Happiness a run, and it comes up HOT about twice as often as another. A pet that wants something
is a better reason to try a board than a number is.

**A happy pet shows it.** On its shelf it gestures of its own accord, about every 20 seconds at 100
Happiness, every 32 at 70, and never at 20 or under (`core/model/idle_mood.h`), so an evening of
games can be seen afterwards and not only read off a bar.

---

## Achievements

The roster is data (`src/core/content/content_achievements.cpp`): one row names where its progress
comes from, the goal, and the payout, and the engine sweeps them. They are **player-level**: they
survive a pet's death and a new egg, like the HackerTag and earned Titles.

There is no achievement browser on the device (three buttons and 224px don't make one worth having),
so an unlock reaches the player two ways: a **banner on the idle home screen**, flashed the next
time the player is looking at it (one earned mid-fight waits rather than being spent on an
empty room), and the **web 'Pedia**, which is where they're read. Deeper rungs pay a **Commendation
Cache**, a container that is only ever earned and never found.

---

## The 'Pedia and the AP

The device hosts a standalone AP; no internet is required. A QR on screen points a phone at the
served site. With an SD card present that's the full bundle from `web/`; without one it degrades to
a plain-text fallback, and the core game loop is unaffected.

State is served as JSON with **string keys, not integer flags**, so it stays readable and
forward-compatible. A creature or item reads as `locked` (hidden behind a placeholder), `seen`
(glitch silhouette + a snarky hint, name masked) or `hatched`/`unlocked` (full reveal). An item's
`unlocked` means **ever held**, not held right now: the same lifetime tally the cuisine ladder
counts, so a consumable does not un-reveal itself by being consumed.

**Food gets its own section, on two independent axes.** Meeting a dish (`items`) decrypts what it
does; winning its **method** off a Decryptogram (`recipes`, `known`/`locked`) decrypts what it
takes. Neither implies the other (dishes are sold on shelves, and methods are never sold at any
price), so a row masks each half separately and says which one it is waiting on. That second gate
is why food has a page of its own rather than a section of ITEMS: it makes a dish an earned entry
rather than a line item.

**The DevTools "exploit" is intentional.** The full dataset is sent to the client and CSS classes
control visibility, so a curious player who opens F12 and strips the `locked` rules can peek at
entries they haven't earned. It's a low-stakes in-universe reward for hacker curiosity, and it
matches what the project is about. Don't "fix" it.

---

## Radio, sensing and pet-to-pet

Two principles: **awareness over safety-rails** (you can be hacked by nearby pets; defence is
equipped, not a default shield) and **consent by presence** (anything that harms your pet needs
another player physically present and powered on; co-presence is the consent token, and absent
friends can only do favours).

**Two orthogonal consents, never one ladder.** The escalating **AUDIT** dial governs how hard the
radio *listens*: Off → Scan (passive discovery, feeds NETS and Hacker Rank) → Scan+Capture (adds
passive WPA-handshake capture). **LINK** governs whether the device *transmits*: ESP-NOW discovery,
broadcasting the operator's HackerTag, pet and crew. Both default OFF and persist separately,
because announcing yourself is a different thing to agree to than listening.

**Reaching the 'net is not a third consent: it has no standing setting at all.** Pressing CHECK NOW
on **UPDATES** is the directive to go online; the job raises the association, reports it as its own
first step (`CONNECTING → CHECKING → the verdict`), and drops it on any terminal outcome. Each job
reconnects, so a firmware install after a check opens its own window. Nothing survives the job and
nothing survives a reboot, so the device is never left sitting on someone's network. What IS
persisted is a stored network: capability, not permission, written only by the setup portal.

The `RadioArbiter` grants exactly one owner at a time: **UPDATE > AP > LINK > CAPTURE > SCAN**. The
CFG **RADIO** screen draws that contention directly: the toggles that are on are indented under a
radio mark, filled for the one on the air and hollow for the ones behind it, with a running update
job drawn in above them for as long as it holds the radio.

**Capture is passive only**: listen and scan, never deauth or inject, at any level. Captures land
as `.pcap` on SD for off-device cracking. A fresh capture is hot and broadcasting briefly, then
goes quiet, and toggling audit off seals it and starts a re-arm cooldown.

**A hot capture is a FLAG, and the contest for it is a hot potato** (`link_play.h`). A new capture
opens a flag on its BSSID and goes Hot. With LINK on, Hot parks the radio on LINK (stepping off
every `kFlagSweepMs` for a sweep), and the HELLO carries `H(bssid ‖ nonce)` and the nonce, never the
BSSID itself. A nearby pet with capture on and no flag of its own hashes its own live scan with that
nonce (opening LINK runs one sweep first, since a capture-mode device is rarely scanning). A match
proves the network is **co-visible to both devices live**, which is the shared authorization context
a challenge needs, and B on that peer challenges FOR the flag. The holder has no say: carrying a
flag is running with it, so it is CAUGHT on whatever screen it is on, the fight opens, and the
screen comes back afterwards. An egg cannot fight, so one that is caught loses the flag on the
spot (`core/model/pvp_battle.h`). The duel is agreed and settled at once whatever the holder is doing; a
screen whose `ScreenRow` says `Caught::Waits` (a cinematic, a Lockout, a hatch) only queues the
holder's view of the fight behind it. The winner takes the flag and goes Hot on a fresh window. The
loser is locked out of that network for `kFlagLockoutMs` of awake time, and a losing holder also
seals, so each loss removes one pet from the contest and the flag ends with whoever holds a full
window. The SHAKE is credited when the flag **banks**; the capture only enters the BSSID in the
ledger (and drops its Sealed Cache), so a lost flag can never be re-captured for credit. A window
that runs out uncontested pays the SHAKE and a second Sealed Cache; sealing early or missing the
network for `kFlagLostSightSweeps` sweeps pays the SHAKE alone. A flag duel in progress holds the
bank, so a window that runs out mid-fight goes to whoever wins it. A reboot banks a held flag
without the bonus, since game-ms cannot resume the window.

**LINK's RESPONSIVE mode guards the home network** (`core/net/link_watch.h`). A
holder beacons every second for its whole window, so a guard hears it with a
`kLinkWatchListenMs` listen every `kLinkWatchPeriodMs` and the radio off in between. It transmits
nothing until it hears a flag on the CREW home network; then it alerts, announces like LINK ON, and
listens more often until nobody has played for `kLinkWatchAwakeMs`. A home flag can be contested
without capture mode or a scan. An armed capture is never interrupted for a listen.

**What the radio finds turns into the walk, and what it FAILS to find does too.** A sighting is
queued, not credited, and an EXPL Wi-Fi event drains one: that resolution is what ROUTES the whole
event, so the headline, the sweep and the flavor lines all state the same fact. An empty queue is
not a penalty: every third dry event summons the area's **GUARDIAN** instead, and a guardian puts a
**SHIBOLEET** to the pet: a riddle drawn in the **CANT**, the guardians' language, with three
replies drawn the same way (`src/core/app/game/game_shiboleet.cpp`).

**A guardian has no sprite: it is a SWARM.** Its body is a boids flock (`core/model/flock.h`)
drawn as `FX_SWARM` (`core/render/swarm.h`): a couple of dozen marks threaded to their near
neighbours, dense in the middle and granular at the fringe, so the thing across from the pet is
visibly not the same kind of thing the pet is. It holds the rival seat in the guardian's own
fight as well as the meeting screens, so one creature has one appearance throughout. What the
flock is doing is a `FlockMood`, a standing disposition with no beat in it: where the meeting has
got to, how it came out, and in a fight how much of the guardian is left. The mood reads as a
SHAPE before it is a colour, so a refusal is a knot, a wrong answer a wide scatter, and a beaten
guardian comes apart rather than dying.

**A meeting is three screens, and the riddle is the middle one.** It opens on the **HAIL**: the
thing arrives, does something the pet can see and speaks, and the foot states how much of that the
pet reads and what a sigil costs. It closes on the **VERDICT**: what the guardian made of the
answer, what that paid or cost, and which button leads where. Every fluency band passes through
both, so the player watches a refusal happen and sees the guardian *do* something when a riddle
is lost. Each area authors
its guardian's reaction per outcome (`GuardianDef::outcomes`,
`src/core/content/areas/area_defs.h`) in the same said-twice pair its greetings use.

**The Cant is legibility as a progression.** A letter the pet has learned (a **SIGIL**) is drawn
as itself; every other is drawn as some other, under a substitution rerolled per encounter. So the
same riddle clarifies in place as sigils come in, and because a substitution preserves width, a
riddle that fits the panel at zero sigils fits at twenty-six. Everything the guardian SAYS rides
that cipher (its greeting, its question and its verdict); what the pet can SEE it doing is
always plain, and the two are authored as one moment
said twice, so a pet that reads nothing still comes away with the gesture, and the words arrive
later underneath something it already understood. Answering correctly always pays
Happiness and sheds Fragmentation. Learning a sigil is **separate and costs one unspent SHAKE**: a
captured handshake is the only thing a guardian trades its own language for. That split is the two
consents held apart on purpose: the AUDIT dial paces how fast the Cant is learned, and gates none
of the walk's rewards behind itself.

**Discovery is deliberately unauthenticated**: the worst a spoofed beacon achieves is a fake name
in a met-list. Heard peers never enter the ESP-NOW peer table, so the roster is bounded by storage
rather than by the 20-peer limit.

**A duel agrees on two fighter specs and one seed, and then nothing else crosses the air.**
Both devices first raise the lower-level pet to the other's level, dealing the missing points at
random from the seed (`levelPvpFighters`), so the pet's build, stage and luck decide a duel.
Combat resolves deterministically from the seed, so both devices rebuild the same fight and step
it locally with the same winner. Both also know that winner before the first blow (`pvpOutcome`), so
a flag duel settles then: a losing holder gives the flag up and saves before it tells the challenger
its fight has STARTED, and the challenger takes nothing without hearing that. A dropped link or a
power-off can lose a flag but never copy one, and nobody can leave a fight that is open. The seed is both devices' coins: the challenger commits to its
coin before it sees the target's, so neither side can pick a winning fight. No Exploit is
available mid-fight: the picker would pause one device and the other cannot be paused. A friendly
duel saves only the win tally; a flag duel moves one SHAKE. The frames are still unsigned, so a
device running modified firmware can send a fighter its pet does not have (`pvp_link.h` states
the bound). Anything worth more than a SHAKE (rewards, ladders, trades, consensual mischief) needs
per-frame signing first, along with the Honeypot/IDS defensive mods.

**Crews** are a player-level allegiance on the Red/Blue axis that outlives any one pet. Enlisting
requires a **home network** (one chosen explicitly from everything the device can see, live scan and
walked history alike) designating the operator its defender. The CREW screen is **four views**
rather than one list, because allegiance is the piece of player identity this device asks you to
author: a hub that states who you are and offers the two sides, a side's own roster, a crew's own
page, and the home-network picker as a modal over the hub. The side is dual-coded down all of them
in one order of authority: the word, then the glyph, then the tint. Each crew grants a signature PVE
Exploit as an extra row in the combat A+C picker, and the Exploit is where the crew's whole
character lives (`src/core/content/content_crews.cpp`): Red's turn on the malbeast, such as banking
damage dealt into Power, and Blue's keep the pet standing, such as negating hits outright. Each is
one `CrewExploitKind` and one case in the single applier: three metering shapes (charges, turns, or
sticky-for-the-fight) cover the vocabulary, so a new crew never widens the Combatant. The **Red/Blue
archetype layer** (Operators: Botmaster/Insider Threat/Ghost vs. Guardians:
Orchestrator/Watchdog/Dispatcher) are the open piece. Their power must live in the flag *contest*,
never in the capture itself.

---

## Releasing

The source is public on GitHub (`AntVena/Malwarium`) under **GPLv3**: a habitat you cannot open
is not one you own, and the licence is where that is enforceable rather than merely meant.

Two workflows in `.github/workflows/`. **gates** runs the normal cycle on every push and pull
request: the native suite, then the S3 firmware build, because `src/platform/esp32` compiles
nowhere else. **publish** deploys to **GitHub Pages**, on a pushed `v*` tag or a manual **Run
workflow** on `main` (`workflow_dispatch`). Pages is the publish host because a device needs
exactly one thing: stable URLs that return bytes. No API, no
rate limit, no cross-host redirect, and the manifest *is* the version pointer, so publishing is
overwriting one file:

```
https://antvena.github.io/Malwarium/manifest.json
```

The same deploy carries **`pages/`**: a landing page and a **Web Serial flasher** at
`/flash/`, plus the three boot images an OTA can never write (`bootloader.bin`,
`partitions.bin`, `boot_app0.bin`). They ride along rather than deploying separately because
the flasher offers whatever the manifest beside it names, and a site one release ahead of its
host would offer a version nobody is holding. `pages/README.md` is that directory's own
standard; `make pages` is the whole publish, and what CI runs.

Cutting a release is: land the release commit on `main`, then dispatch `publish.yml` on `main`
(**Run workflow**, or the Actions API) straight away. A Claude session pushes its `release v...`
commit to its own `claude/**` or `ccr-*` branch instead, and `release-merge.yml` does both steps
once the gates pass there: it fast-forwards `main` and dispatches publish. **Bump both versions first**:
`include/version.h` and `web/VERSION`. A device installs only what beats what it already runs, so
an unbumped publish is one nobody receives, and bumping both means never having to work out which
one moved. `make manifest` validates its own output with the device's parser before anything is
served, so CI cannot publish a manifest the device would reject, which from the operator's side
is indistinguishable from a dead network.

Tags are not used. `make pages` reads the version from `include/version.h` and `web/VERSION`
and never from the ref, so the dispatch publishes exactly what a tag would, and the release commit
is the record of a release. (The workflow still answers a pushed `v*` tag; nothing needs one.)
**Pushing `main` is half the job**: until publish runs, nothing is offered to any device, and the
only symptom is a version nobody is running, so the dispatch follows every release commit,
without waiting to be asked.

Each deploy replaces the whole site, so only the current artifacts exist and older URLs 404. That
costs nothing here: rollback is trial-boot to the inactive OTA slot, not a re-download. The web
bundle is written by `tools/make_web_tar.py` rather than `tar` so its bytes depend on its contents
and nothing else: a digest published over an archive that moves with the build is a race the
device loses as `Corrupt`.

**When to publish: whenever the gates are green.** Shipping is pull-based (a device checks, sees a
higher code, and asks its operator), so a release interrupts nobody and needs no permission. A
save bump is not an exception: the stream is append-only (`deserializeSave`), so a previous
firmware rolled back underneath a newer save reads the prefix it knows and loses only what the
newer build appended, and that ships without asking. Two changes are the exception, because no
later release undoes them: a save change that **breaks the append-only stream** (one that has to
raise `kOldestAcceptedVersion`, so a rollback would find a save it refuses, which reads as a
fresh hatch) and a **partition-table or bootloader change** (an OTA writes neither, so every
device needs USB). A **new game or game mode** also waits, for a different reason: the owner sees
how it plays first, sound off included.

The second of those is what `/flash/` is for. It writes all four boot images, so a table or
bootloader change costs a remote operator a cable and a browser rather than a toolchain: the
difference between an awkward release and a recall. It is still a change to confirm before
releasing, because it reaches nobody who doesn't plug in. Everything else ships.

---

## Read order for a cold start

`CONTRIBUTING.md` → `docs/MASTER_TODO.md` (what's open) → this file → then the `README.md` in
whichever folder you're about to work in.
