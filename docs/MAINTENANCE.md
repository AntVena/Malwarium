# Malwarium: Maintenance Routine

A recurring self-review pile. Start a session with **"let's do a maintenance run"**: pick the item
below with the oldest "Last run" date (one marked *never* comes first), do it fully, then bump its
date and commit. The date is the only breadcrumb this file keeps; what the run actually found goes
in the commit, and anything left open becomes a row on `docs/MASTER_TODO.md`.

**Philosophy:** docs describe **current state and open work**. `git log` is the changelog. The
specific rule: cite **how/where**, never **when**. Leave out *when* something was decided: a date
doesn't change what a reader should do. *How/where* (the mechanism, the file:line, the structural
reason something is the path of least resistance) is worth keeping, because it lets a reader judge
whether the reasoning still holds, and it usually carries the *why* for free. Verify a doc's
claims against the code before relying on them. Nothing keeps a doc in sync with the code.
Maintenance runs keep the docs that way through small, regular passes.

**Take turns.** Several sections often share a date, and a session of many runs would then keep
going back to one reviewer. The reviews go round in this order, one run each, and the next is the
one after whichever ran last:

1. The design panel (screens)
2. The game design panel (rules)
3. Failing halfway (what an interruption leaves)
4. The three code readers (one section of the game)
5. The Robert C. Martin review (one file, by chance)

Run one of the pile's other sections, oldest first, each time the circle comes round. End the
commit message with `Maintenance: <section>`, which is how the next session finds its place. A
review with nothing new to look at passes its turn, and an owner who asks for one gets it at once.

## The pile

### Docs cleanup / decision-history sweep. Last run: 2026-12-29
Two surfaces, two rules, and one prose style across both.

**Docs (`docs/`, and the standards beside the code):** cull dated historical narration (session logs, "shipped on <date>",
"supersedes the section above"), session-provenance framing ("this session found…"), and migration
narration ("X now lives on…", "the old Y", "previously applied inside…", "[retired]"). Keep
still-open items and the rare bare "Last updated: <date>" freshness marker.

**Code comments (`src/`, `test/`, `tools/`, `include/`):** enforce `docs/COMMENT_STANDARD.md`. A
comment says what the thing is FOR / how to use it / what consumes it, and never points back at the
planning board. Sweep for the strip-list there (`§`-refs, spec-doc names, `FB-*`/`D#`/`S#`/`M#`/`Phase
N` IDs, `(PO)`, `backlog`/`Feedback`/`MASTER_TODO`, dates/session tags, change-narration, state tracking such as "TBD" or "restore before ship") and honour
its keep-anyway exceptions (other-code refs, living how-to standards, `vNN` save notes + migration
tests, and the domain terms that only look like refs: EAPOL `M1`–`M4`, `S3`/`C5`, `D0`–`D3`, world
`Area 0`–`3`). Cross-check any claim against the actual code before trusting it.

**Prose style (docs and comments):** hold both to COMMENT_STANDARD's *Write plainly*. Comments
hold no em dashes (the gate fails on one), and neither should docs: rewrite any you find. Rewrite
contrast framing ("X, not Y", "rather than", "not just") into a plain statement where the
contrast carries no decision, and delete sentences that add emphasis without a fact. Docs
first: they are read more often than any one comment.

### Self-architecture review. Last run: 2026-12-29
Check the `game_*.cpp` module split for size creep past ~600 lines. Look for cross-file duplication,
dead code, and orphaned helpers that should have moved to `game_internal.h` or been deleted. Verify
actual file sizes, don't trust what a doc says they are. Sources are globbed (`CMakeLists.txt`,
`build_src_filter`), so a new unit needs no build-file edit, and a split costs only the time to
review it. When a unit is big but one concern (a dispatcher, a flat save mapping, a
screen-per-function render file), leave it and say so: length that follows from the number of cases
is not creep.

**Audit against CONTRIBUTING's *Structure* section.** Its rules say how code here is
written; this run finds where the code falls short. Look for:

- the same widget or calculation at more than one site (grep its SHAPE, since copies go by
  different names);
- a helper in a header its would-be callers can't include;
- a dispatcher that does its cases' work;
- copies that have drifted apart;
- an include that points up the layers (`app`, `ui`, `model`, `content`, then `render`,
  `net`, `audio`, `device`): `git grep '#include "core/<higher layer>/' -- src/core/<lower layer>`.
  The last four are peers; `core/device/platform.h` takes the two leaf vocabulary headers
  `core/render/color.h` and `core/audio/sound.h` from them, which is expected;
- a draw function with more than four inputs, or a `bool` parameter;
- a type with more than one reason to change. A new feature added straight into `Game` is a
  finding (`src/core/app/game/README.md` says what stays there).

Verify a refactor that touches drawing against `./tools/screens.sh` rendered BEFORE the
change. The frames are deterministic, so `diff -rq` of the two directories is a
byte-for-byte proof.

**Measure functions as well as files.** Mass collects inside individual functions, where a
file-size check cannot see it: a unit can sit near 600 while one function in it runs past 400.
`python3 tools/smells.py long` lists every function over 80 lines with its `case` count, then
apply the same one-concern test. The dispatcher exception is the one to apply honestly:
**count the `case` labels before granting it.** A long `switch` over a vocabulary is fine; a
long if-chain is accumulated special cases wearing the same length, and the two are
indistinguishable by line count alone.

**The smells, by name.** These are the shapes that have turned up here, each with the case
that showed it. Run `python3 tools/smells.py` for the finders; the judgement is yours.

- **A formula written out where it is used.** The LCG step was typed in 66 places and the
  derived-sprite name (prefix plus upper-cased id) in six, each copy a place a change can miss.
  `smells.py repeated` lists any statement in four or more files. A copy that sits next to a
  comment saying it must match another is the same smell, admitted.
- **A pair kept equal by hand.** Two functions that must mirror each other (the save codec's
  writer and reader) drift with nothing to catch it but a round trip. State the pair once.
- **A function that is its own steps.** A function past a screen whose body is a sequence of
  commented blocks wants each block named (`applyCombatResult` became five calls).
- **A dispatcher doing its cases' work.** A `switch` whose cases run fifty lines each
  is a dispatcher only once each case is one call.
- **A flag argument.** A `bool` that picks a behaviour reads as a bare `true` at the call
  site; an enum the call site names says what it picks (`Opener::Enemy`). `smells.py flags`
  lists every `bool` parameter; one that carries a value (`won`, `ok`, a setter's `on`) is fine.
- **Comments holding up the code.** `smells.py comments` lists the files with the most comment
  lines inside functions for their code. Read each one asking what name, type or table would
  let the comments go, and make that change. The three code readers want different things
  from a comment, and together they place every one: it repeats the code (delete it), it
  promises a rule (Feathers: a gate or a `static_assert` says it and is checked), it explains an
  arrangement (Hickey: untangle the arrangement), or it tells a caller what they need
  (Ousterhout: keep it, once, on the declaration). What is left in a function body is a reason
  from outside the program.
- **Two of something, spelled out.** A pair of fields or branches named for their case (a
  "newer" flag for the firmware, another for the site) where a third is plausible wants to be a
  row or an enum value.
  `smells.py twins` lists `bool` fields that share a word, which is how most of them look.
- **Feature envy.** `Game` reaching into several of one record's fields to run a rule (the
  dying window) means the rule belongs on the record.
- **Bookkeeping by hand.** Code that counts its own separators, indices or commas (the 'Pedia
  JSON's first-flags) wants a small type that keeps the count.
- **A second copy of a roster.** An if-chain over content ids (`"worm"`, the four strike
  sheets) is a table the content already holds. Ask the row, or derive the name.

Fix what is small in the run, and put the rest on the board with its size.

### The Robert C. Martin review. Last run: 2026-12-29
Let chance pick the section, so nobody steers it to code that is already tidy:

```
git ls-files 'src/core/**/*.cpp' 'src/core/**/*.h' 'src/platform/**/*.h' | shuf -n 1
```

Take that file and the collaborators it leans on, and review it as the author of *Clean Code* and
*Clean Architecture* would on opening it cold. The architecture review above looks for smells
already named; this run is for the objections nobody here has written down. Ask at least:

- Does each function do one thing, at one level of abstraction, under a name that says it?
- Who are the actors that could ask for this unit to change? More than one is a finding.
- Do the dependencies point at policy? Does a rule know about a screen, a radio or a save?
- Would a new case be a new row or a new class, or an edit to code that works?
- Which comments apologise for code that a better name would fix?
- Do the tests read as a specification, or do they pin the implementation?

**Have the argument every time, and keep no record of who won it.** Bring each objection to the
owner in the session with what he would say, what answers it, and a recommendation: fix it, or
leave it for now. Leaving it is often right, and the discussion is worth having either way. A
"left on purpose" list, a comment defending the choice or a note in the commit would tell the next
run to skip it, and the code around it will have changed by then. A smell that holds up will keep
holding up. One that comes up run after run is telling you something.

### The three code readers. Last run: 2026-12-29
Take one section of the game at a time (a feature and the files it lives in), read it as each of
the three, then break its rules on purpose. Tell the owner each one's read of the section in plain
words. The reads are the reviewer's published ideas applied by whoever runs this, so they share
that person's blind spots; *Failing halfway* and *The new player's play-through* below exist to
catch some of those.

- **John Ousterhout: is it simple to use?** Does a type hide more than it asks its callers to
  know? Is there a step every caller has to remember (a save, a cleanup)? Move it inside the
  action. Which code could go with nothing lost?
- **Rich Hickey: are two ideas tangled into one?** Is one value standing for two facts? Does one
  step undo two different things ("the old pet is gone" and "the player is gone")? Is something
  stored that could be worked out?
- **Michael Feathers: what would notice if this broke?** Which behaviour does no gate hold? Where
  can a gate reach it without building the world first?

**Break the rules on purpose.** `python3 tools/break_rules.py <file>...` breaks every rule in the
section's files one at a time, on copies of the tree, and runs the whole native suite against each.
It ends with the rules nothing noticed. `rules.yml` does the same after each release for the
lines it changed, and keeps what no test noticed in one GitHub issue, *Rules no test notices*:
start from that list, then break a whole section's files here. Sort them:

- **It matters to a player:** write the gate, then break the rule again and watch it go red.
- **Breaking it changes nothing:** the line is dead or repeats another. Delete it, or leave it when
  it guards against a damaged save or bad content. Never write a gate just to raise the count.
- **Only a golden walk noticed:** the frame moved, but nothing says what rule was lost. Give it a
  gate of its own if it matters.

When a new gate fails on code nobody touched, find out which of the two is wrong before changing
either.

**Speed, memory or battery trouble gets a fourth reader, Mike Acton:** what data does this touch,
how often, and what does the hardware really do with it? Call on him for a measured complaint.

### Failing halfway. Last run: 2026-12-29
What is left if this stops partway through? Look hardest wherever the game **waits**, because that
is where power is lost: a line to choose, a death to acknowledge, a reveal, an open run.

- **Pull the plug at every pause.** Load the game again from what the store holds at that moment.
  Is the player's record whole? Is anything charged or paid twice? Does it come back to the same
  choice, and can the pause be used to escape a loss?
- **Refuse the write.** A full card, a store that says no, a heap too tight to save. Does the game
  know it failed, try again, and avoid telling the player it worked?
- **Cut the line.** A download, a duel, a capture or a scan that ends early. Does the screen report
  what happened, or what was expected to?
- **Break the undo.** Where a step clears one thing and then writes another, what is lost between
  the two?

`MemSaveStore` and `RefusingSaveStore` (`test_gates.h`) stand in for the flash. A screen added since
the last run that waits for the player needs a gate that restarts on it. `test_unplugged.cpp` holds
those, with one that pulls the plug at random; what that one cannot see is a screen that says
something is won before the game has banked it, so read each new verdict for that.

### The design panel. Last run: 2026-12-29
Three designers look at the same screens together, and only what survives all three is a change.
One at a time they undo each other: the label one adds for clarity is the clutter the next removes.
`.claude/skills/design-panel` runs this at any time, on every screen or on the ones just changed.

**Look at pictures, never at code.** Render with `./tools/screens.sh`, then view each frame large
enough to read, beside its siblings. Open the code only to learn why something is as it is.

**Each looks alone first**, so the first opinion does not set the others:

- **Susan Kare: the icons.** Told by silhouette at real size, with the label covered? Does it look
  like something else the game already draws? In a set, is what differs the part that shows?
- **Don Norman: the controls.** Without having been taught, what does each of the three buttons do
  here? Does the screen show that a press landed, and why a verb is refused? Is there a way back?
- **Edward Tufte: the clutter.** Which marks would nobody miss? What is said twice? What moves, and
  does it move because the reader needs it to? Is the space between things doing its job?

**Then settle it in one conversation.** For each finding, write what the other two would say:

- All three gain, or two gain and the third loses nothing: do it.
- They pull apart: look for the version that answers both (`+4` at the end of a full row keeps it
  short and still says there is more). If none exists, readability at arm's length wins, then
  knowing what the buttons do, then quiet.
- It changes the look of the whole device, or replaces hand-drawn art: show the owner a before and
  after picture and ask.

**Check a finding before acting on it.** `assets/VISUAL_LANGUAGE.md` may already answer it, a
focused name may be caught mid-scroll, and a scene may be a worst case nobody meets in play.

**A settled argument becomes a rule in `assets/VISUAL_LANGUAGE.md`**, with the reason that settled
it. A later panel may not reverse a written rule on taste: it brings the owner what has changed.
Hold the fix with a gate where one can fail, and report the panel's reads in plain words.

### The game design panel. Last run: 2026-12-29
Three game designers look at the same rules together, and only what survives all three is a change.
One at a time they pull the game about: the reward one adds for effort is the chore the next takes
out. `.claude/skills/game-design-panel` runs this at any time, on the whole game or one part of it.

**Look at the numbers, and at what a player would do about them.** The rules are `include/tunables.h`,
the content tables and ORIENTATION's care and currency sections. For each reward, find the fewest
presses that earn it. For each choice, ask when each answer is the right one. To compare builds or
moves, play a few thousand fights from a throwaway program: the arena already makes rivals with
legal kits (`tourneyEntrant`). That program stays out of the repo.

**Each looks alone first**, so the first opinion does not set the others:

- **Mark Rosewater: the player**
  ([twenty lessons](https://magic.wizards.com/en/news/making-magic/twenty-years-twenty-lessons-part-1-2016-05-30),
  [ten things every game needs](https://magic.wizards.com/en/news/making-magic/ten-things-every-game-needs-part-1-part-2-2011-12-19)).
  Is the fun way to play also the way that pays best? Does the player always have a goal, and a way
  back after falling behind? What is each part meant to make them feel? What is theirs alone?
- **Soren Johnson: the choices**
  ([Water Finds a Crack](https://www.designer-notes.com/game-developer-column-17-water-finds-a-crack/),
  [Playing the Odds](https://www.designer-notes.com/game-developer-column-9-playing-the-odds-3/)).
  Where is one answer always right? Which reward comes for no risk and no thought, so that a player
  grinds it instead of playing? Where luck decides, are the odds shown, and is it ever a nasty
  surprise?
- **Daniel Cook: the loop**
  ([Value Chains](https://lostgarden.com/2021/12/12/value-chains/),
  [Loops and Arcs](https://lostgarden.com/2012/04/30/loops-and-arcs/),
  [Cozy Games](https://lostgarden.com/2018/01/24/cozy-games/)).
  Follow each thing the player earns: what is it spent on, and does that end in something they care
  about? Does what comes in ever swamp what there is to buy? Which parts repeat, and which are used
  up once? Does looking after the pet feel like care, or like nagging?

**Then settle it in one conversation.** For each finding, write what the other two would say:

- The game hides a rule or its odds, or a screen and a rule disagree: fix it.
- It changes what something pays or costs, how hard it is, or how it feels to play: ask the owner,
  with the numbers and one recommendation. This panel can count presses and wins. It cannot feel
  whether the game is fun.
- Two readers pull apart: say so in the question, because that is the choice being made.

**Some answers are already given.** Malwarium is its own thing, so "pet games usually do this" is no
argument. A pet never ages or grows more fragile. Check ORIENTATION and the comment on a number
before calling it a mistake.

**A settled argument becomes a rule in ORIENTATION**, with the reason that settled it, and a later
panel may not reverse it on taste.

### The new player's play-through. Last run: never
Every other look at the screens judges one still picture at a time. This one judges the game over
time: play the first thirty minutes from a wiped save, knowing only what the device says. Use a
board, or the browser demo; the demo has no radio.

Write down as you go, before explaining any of it away:

- the first moment you did not know what to do next, and what the screen was saying;
- each press that did nothing, or did something you did not expect;
- each wait that dragged, and each reward that went by too fast to enjoy;
- anything explained before you needed it, or long after;
- what you wanted to do next when the time was up. If the answer is nothing, that is the finding.

**The best run is one you watch.** Hand it to somebody who has never seen it, say nothing, and
write down where they stop. A session that cannot hold a board can only walk the screens in order
and read them, which finds missing signposts and cannot judge pace or fun: say which kind of run it
was, and leave the date alone unless somebody played.

**With two boards to hand**, also play what one cannot show: a duel, a flag, an update installing,
and the screen sleeping and waking.

### Design consistency pass. Last run: 2026-12-29
Spot-check shipped screens against the system they're authored to (`assets/VISUAL_LANGUAGE.md`,
`assets/CREATURE_VISUAL_RULES.md`) and against each other. Look for a screen that solves a
problem differently from its siblings. Fix the standard to match reality, or if the drift looks
like an undocumented real decision, surface it explicitly.

**A rule serves the player, so it bends before a screen does.** When several screens break a
written rule the same way and read clearer for it (A SWITCH on the action pickers, C DELETE in
the text editor), the rule was too narrow: write the case into the standard. Change the screens
only where the departure is the less clear of the two.

### Screen separation pass. Last run: 2026-12-29
Take the contact sheet (`./tools/screens.sh`) and go screen by screen through every one that
stacks **multiple distinct row groups**, asking one question: can a reader tell where one group
ends and the next begins, without reading the words?

The trap this run exists to catch is **emphasis spent where separation was already free**. The
item detail page is the worked example: its `ITEMS` banner carries `FontFace::Bold`, but that
banner already sits at the top of the screen with a rule under it. It was never the thing a
reader could lose. The groups below it (the readout grid, the prose, `HAVE`, the gate line)
are the ones running together with nothing between them, and they get no help. Emphasis landed
where it was cheapest to apply rather than where the screen needed it.

Use these four levers, in this order. The cheapest one that works wins:

- **Spacing and grouping.** Bands whose height is reserved regardless of content (the detail
  pages' `kDetailPanelTop`/`Bottom`) leave dead gaps mid-screen and none at the seams.
- **Rules and indentation**, which the header band already uses.
- **`Pal::INK` vs `INK_DIM`**, the separation that costs nothing and survives grayscale.
- **`FontFace::Bold` last**, and only where the other three don't reach. A screen gets one
  emphasised element (VISUAL_LANGUAGE §2.3), so a new use takes that slot.

Where a screen reads fine, say so and move on; the output that matters is the handful
that don't. Anything needing a real layout change becomes a row on `docs/MASTER_TODO.md` rather
than being done inside the run.

Two things the sheet will show you that are NOT findings. A focused name cut mid-word on a list
row is `drawTextMarquee` caught mid-scroll; every other row stops on a whole character and ends in
three dots. And a band that ends short of the screen is only a defect if the group BELOW it has
nothing separating it; empty canvas under the last group is just empty canvas.

### Stale cross-reference sweep. Last run: 2026-12-29
Grep for links/citations across the docs (file paths, line numbers, `D#`/`S#`/`C#`/`FB-*` row
IDs), and verify they still resolve to something real. Fix or remove dangling references.

**Check symbols and section numbers first; paths rarely break.** A path-shaped scan is almost all
noise here, because the docs cite by basename and partial path on purpose (`game.h`,
`core/ui/theme.h`), and because four classes of unresolvable path are correct: generated artifacts
(`malwarium.wasm`, `manifest.json`, the boot images), the untracked `_attic/`, a hypothetical path
introduced by *e.g.* (`pirate_bayou/bosses.cpp`. An illustration of a split that has not
happened), and `diagram.json`, which `sim/README.md` says is deliberately uncommitted. Resolve a
citation by SUFFIX against the tracked set before believing it dangles.

The two that pay are the ones a mechanical grep for links never reaches:

- **Symbol citations**: a backticked identifier is a claim about code, and code is renamed under
  docs that are not rebuilt. Extract the constants, *Type::member* pairs, camelCase names and
  *fn()* calls out of the backticks and check each against the tree. Look for near-misses: a name
  that reads right but resolves to nothing, one noun off what the code calls it (a *RampFor*
  where the member is a *SpriteFor*, a *Tokens* where the type is a *Grid*). Note a miss in prose
  rather than pasting the dead name back in, or this entry becomes the next run's own dangling
  symbol. When one is wrong, read the surrounding prose too: a citation that stale usually
  describes the superseded DESIGN as well, not only the old name.
- **`§N` section refs**, which have to be resolved against the TARGET doc's headings, not the
  citing one. Two conventions look like breakage and are not: `VISUAL_LANGUAGE §0.4` addresses
  the fourth numbered item inside §0 rather than a subsection, and a bare `§N` in a sentence
  naming another doc belongs to that doc. The breakage that does happen is a number pointing at
  the wrong section: a lettered manifest still cited as `§4` for what is now `§D`, or `§4` used
  to mean *stage 4* in a doc where `§` means section.

Also check that a doc which ROUTES to another for a process actually finds it there: the routing
line and the section it points at are two places one process is described, and only one of them
gets updated.

### Test/gate health check. Last run: 2026-12-29
Run the gates. Confirm native gates and the S3 build are actually green, not assumed green from
a doc. Look for test debt: tests asserting behaviour that no longer occurs in
real play.

**Check that each gate RUNS.** Every harness or command
`docs/TEST_STRATEGY.md` names has to appear in `tools/gates.sh` or `.github/workflows/gates.yml`,
and the workflow's branch filter has to match the branch a session pushes to. If either is
missing, the gate is green only because it never ran.

**A test that returns before its first `CHECK` passes vacuously** whenever its precondition is
false. Scan for early `return`s ahead of any `CHECK`, and make a compile-time precondition
checked both ways rather than skipped.

**For behaviour no longer in real play, look for production code that only tests call**: a
non-debug `Game` method with no caller under `src/`. Most are read-only accessors over state play
produces, and those are fine. The ones that matter carry LOGIC nothing in play runs,
which the tests then hold in place.

### Content/tunables standard drift. Last run: 2026-12-29
Check new content against `src/core/content/CONTENT_STANDARD.md`: structured effect vocabulary (no new
scalar-field sprawl or `if (id == "...")` branches), one-file-per-type under
`src/core/content/content_*.cpp`, and (the easy grep) no single-entity magnitude in
`tunables.h`. Sweep: `grep -nE 'constexpr .* k\w+ *=' include/tunables.h` and flag any whose
comment names ONE item/mod/move/creature. Inline it onto that row. Verify claims against code.

### Unused-include sweep. Last run: 2026-12-29
The clangd "included header X is not used directly" warnings are noise to read past. The
`game_*.cpp` units collect the most, because a new unit copies its sibling's include block.

**What a scan can test.** `game.h` takes `core/ui/ui_state.h` for the screen ids `Game` holds and
no screen header, so stripping a screen header is a real test of whether a unit draws through it.
`game_render.cpp` is the render dispatcher and keeps every screen header; every other unit keeps
only the screens it enters. Nothing `game.h` includes pulls `widgets.h`, `layout.h`, `font.h`,
`palette.h` or `generated/assets.h`, so those are testable in every unit.
Re-run the sweep when a unit is split or a header moves.

**What a scan cannot test** is the `core/model` half: `game.h` hands every TU `combat.h`,
`save.h`, `registry.h`, `framebuffer.h` and `platform.h`, so "it still compiles without it" proves
nothing about those until `game.h` stops including them.

**Grep a header's constants as well as its functions and types.** A symbol scan built from
function names alone would clear `canvas.h` out of `game_core.cpp`, which uses it only for
`kHeartbeatMs`. The build is the gate; the scan is only the finder.

The finder doesn't need clangd. `clang-tidy -p build -checks='-*,misc-include-cleaner'` over
the `src/` entries of `build/compile_commands.json` runs the same analysis, which is what a
session without clangd (a remote one) reaches for. Its blind spot is the one `game.h` creates:
a type `game.h` only forward-declares, used through a `Game` member that returns it by value
(`statSources()`'s `StatSources`), is instantiated in the calling unit without the
unit ever naming it, so the scan calls the header unused and the build disagrees. A
template whose body sits in `game_internal.h` (`screenHold<>`) is the same blind spot at
link time. Put the reason on the include line when the build says keep, or the next run
strips it again.

Method: trust the clangd `unused-includes` diagnostics as the finder, **verify a real host build
still compiles after each removal**, and note that the native gate is authoritative. Don't
remove a device-only header while building host-only, or vice-versa. The device tier has its own
compile database (`tools/compiledb.sh`, `src/platform/esp32/.clangd`), so its diagnostics are
worth the same trust as the host's; a file lighting up whole means the database is stale. Removable is not the same as
wrong: an include a unit uses DIRECTLY stays even when some other header happens to supply it, and
the trap in a mechanical scan is a symbol that only appears in a comment.

### Asset manifest accuracy audit. Last run: 2026-12-29
Cross-check `assets/ASSET_MANIFEST.md` status markers (☑/▨/☐) against what's actually in
`assets/` and wired into `embedded_content.cpp`. Flag mismatches in either direction
(claimed-delivered-but-missing, or shipped-but-still-marked-TODO). Audit the **File** column
as well as the marker: a path goes stale when files move between `icons/`, `sprites/` and
`ui/`, and no status marker shows it. An `_attic/` file may share a basename with a live one
(the superseded drawing), and a naive stem→path map resolves it to the parked copy. The attic
is gitignored, so a `⌫` path is checkable only against `git ls-files assets/_attic`: a
missing one means the drawing never left the machine that parked it, which is not something a
manifest edit can fix.

**Three ways a marker check cries wolf**, all of which look like "claimed ☑, not compiled":
`engine-drawn` rows (`UI_GAUGE`, `UI_SCROLLBAR`, `UI_HEALTH_BAR` …) are delivered as code and are
correctly absent from `assets.h`. Read the File column before flagging; a row id can be a FAMILY
name that expands (`ICON_LOG_EVENT` → `_ITEM`/`_WARN`/`_COMBAT`, `UI_OVERRIDE_PIP` →
`ICON_OVERRIDE_PIP{,_SPENT}`); and `assets.h` declares sprites as `ASSET_<ID>`, so an id-prefix
grep that forgets a prefix (`BG_`, `FX_`) invents missing rows. Check the expansions and the
`ASSET_` form before believing any mismatch.

**Also ask whether the row should exist at all.** Any asset whose id is derived from a content
row (`ICON_ITEM_<ID>`, `ICON_MOD_<ID>`, `ICON_MOVE_<ID>`, a creature's `spriteName`) must NOT
have a per-row table in the manifest. That is a hand-maintained mirror of `content_*.cpp` that
drifts without failing anything. The manifest's lede states the rule; enforce it. A row earns its
place only by carrying an art *rule* or a quality judgement no code holds.

---

Add a new entry here when a new recurring quality dimension comes up. Keep each entry to *what it
checks*, *where*, and what currently blocks it.
