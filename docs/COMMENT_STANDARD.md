# Malwarium: Comment & Doc-Prose Standard

How to write comments (and `docs/` prose) so they orient a developer **in the moment** and don't
rot. Hold every new or edited comment to this. The "docs cleanup" item in `docs/MAINTENANCE.md`
fixes existing prose; this doc keeps new prose from needing it.

## The principle

A comment earns its place only by saying what the code cannot, concisely:

1. **WHY is it this way?** The constraint, the trap, the alternative that fails.
2. **WHERE else is it used?** The consumer or collaborator, when it lives in *another* file.

It never restates WHAT the code does. A restatement duplicates the code, goes stale when the
code changes, and then disagrees with it, which reads as a bug. If deleting a comment would not
leave a reader confused, delete it.

**A comment must never point back at the planning board.** `docs/MASTER_TODO.md` decides *what* to
build, one card per piece of work. You don't write the card number on the code. Once the work is
built, the card tells a reader of the code nothing. Cite it in the commit message if anywhere. The
code plus `git log` are the living history; a pointer to a waterfall doc just rots the moment that
doc moves, and adds nothing a reader-in-the-moment needs.

The unambiguous half of that is a build gate: `tools/check_comment_standard.py` runs as the ctest
`comment_standard` and fails on a board name, an `FB-*`/`Phase N` id, an attribution or a date in
any comment under `src/`, `include/` or `test/`. It also fails on the past-tense half of **change
narration** ("it used to be", "now lives in", "superseded", "replaces the old", "this session
ships") exempting the save-migration units and any comment naming a `vNN` wire version, per the
exceptions below. The present-tense half ("no longer", "the old X", "was removed") reads identically
to ordinary current-state prose and is deliberately not gated, so it is still on you; so are bare
`§` refs.

**Doc prose follows the same rule and describes current state.** Cite *how/where* (the
mechanism, a `file:line`, a sibling symbol), never *when* (a date, a session, a milestone).
`git log` is the changelog.

## Don't write (strip on sight)

- **Planning-board pointers**: `§`-section refs into the board, design `Area N` labels.
- **Planning / row IDs**: `FB-*`, `D#`, `S#`, `M#` and `Phase N` milestone/build labels,
  `backlog …`, `Feedback #N`, `MASTER_TODO`, `Next-phase`.
- **Attribution**: `(PO)`, "the PO asked for", "PO noted", "cowork decided".
- **Time / session provenance**: dates (`2026-07-19`), "this session", "reworked <date>",
  "redesign (…)", "shipped on …".
- **Change narration**: "the old X", "used to", "no longer", "previously applied inside", "now
  lives on", "replaces the old", "superseded by", "[retired]". Describe the **current** state
  instead; if the *why* still matters, state it as a present fact ("opened lazily to avoid a
  file-count blowup"), not as a change story ("we used to open eagerly, which…").
- **State tracking**: "TBD", "TEMPORARILY", "for early testing", "first-cut", "retune when X
  lands", "restore before ship", "still unverified". The value in the code is the value that
  ships, and nothing reads a comment to find out what is unfinished. If a value is wrong, change
  it; if work is open, it is a board entry. `check_comment_standard.py` fails on these.
- **Opinion and unenforced rules**: taste, persuasion, or a "rule" the code does not
  enforce ("held to the same ceiling every other fighter is"). A reader takes a stated rule as
  binding, then designs around a limit that does not exist. If it is a rule, enforce it in code or
  a gate and let the comment point there; if it is a fact the code doesn't show, state the fact.

## Do write

This list says what a comment MAY carry. Each comment still has to pass the deletion test: if a
reader would not be confused without it, leave it out. Valid is the floor for a comment, and
needed is the bar.

- What the thing is for, how to use it, worked examples.
- The **why** behind a non-obvious choice, phrased as the reason it holds today.
- **References to other code** (a sibling file, a class/function/tunable name), when the
  collaborator or consumer lives elsewhere and a reader needs to go there to understand this
  code. `resolveMaint() → addCareMistakeShielded`, `game_hacker.cpp`, `dev_config.h`,
  `Nav::PostEncounter` all orient you *in the codebase* and stay.
  - **Name the symbol over the file.** A symbol is greppable and survives a move. A file name
    records where the code sat when the comment was written, which is provenance.
  - **When code moves, do not repoint comments that name its old file.** Drop the file name
    and keep the symbol. Add a location only when its absence would confuse a reader.

## Write plainly

Comments and docs are technical instructions for the next developer. Write them the way you
would explain the code to a colleague at the desk: the fact, the reason, the place.

- **No em dashes.** Use a period, a colon, a comma or parentheses. `check_comment_standard.py`
  fails on any em dash in a comment under `src/`, `include/` and `test/`, and names its line.
- **No contrast framing.** "X, not Y", "not just X but Y", "rather than Y" and "the point isn't
  Y, it's X" make a reader hold an idea only to drop it. State X. Name an alternative only
  when a reader would otherwise choose it, and give the reason it fails.
- **No filler that sounds like insight.** "Which is the whole point", "exactly the kind of",
  "the one thing", "quietly", "and that is the trade". Each of these adds emphasis and no
  information. If a sentence can be deleted without losing a fact, delete it.
- **Plain words.** Prefer the common word. Use capitals for emphasis rarely, and only on the
  word that decides the reader's next action.

Before:

```cpp
// Every other XP grant persists immediately rather than leaving it to the debounced
// autosave — a level-up is exactly the kind of progress that must survive a reboot
// moments later, not just eventually.
```

After:

```cpp
// Persist now: the debounced autosave can lose a level-up to a reboot. Every other XP
// grant (finishCombat, finishBossRound) does the same.
```

The existing tree predates this section. Fix a comment you are already editing; the
maintenance run's docs cleanup sweeps the rest.

## Legit exceptions (they look like refs, but keep them)

- **Living "how to add X" standards**: `src/core/content/CONTENT_STANDARD.md`, `src/core/content/LINE_MOVE_IDENTITIES.md`,
  and this doc. Pointing at these *is* "how to use," so it's allowed.
- **Save-schema `vNN` version notes** and **save-migration test comments**: the old wire format is
  the test's subject, so describing it describes the code.
- **Domain terms that collide with ref syntax**: the WPA 4-way handshake messages `M1`–`M4`
  (`eapol.*`), board names (`S3` / `C5`), SDIO data pins (`D0`–`D3`), and the in-game world areas
  (`Area 0`–`Area 3`, e.g. Citrus Circuit). These are the *thing itself*, not a reference to a card.

## When in doubt

Read the comment as a developer who just opened the file cold. If a token only helps someone
cross-referencing a planning doc, cut it. If it helps you understand or use the code right here,
keep it.
