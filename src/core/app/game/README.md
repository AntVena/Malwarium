# `src/core/app/game/`: the screens and runs `Game` holds

`Game` holds one of each record, run and screen, and routes input and ticks to them
([CONTRIBUTING.md](../../../../CONTRIBUTING.md), *Where state lives*). Read this before adding a
screen or a run here, or a gate that reads one.

## How a screen is cut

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

## How gates reach them

Gates read a screen or a run off the type itself: `Game` exposes each one once, read-only and under
the type's name (`archScreen()`, `itemsMenu()`, `shiboleetMeeting()`; a run in play by pointer, null
when there is none: `wifiEvent()`, `cryptogramRun()`), and keeps no method that only forwards one of
its reads. A read the screen answers through its host (`archPickRowCount()`, `shopStatusLine()`) is
a question to the game and stays, as does one `Game`'s own code or the platform calls.

Gates take the step play takes. A `Game` step that a screen or the walk calls is public under
its own name and a gate calls it (`buyRigUpgrade(row)`, `startShiboleet()`). A gate stages a
record through the record (`liveOperator()`, `livePet()`, and the record's own methods). `Game`
keeps a test seam only for what play cannot reach in test time (a world event, a roll, a clock
a gate cannot wait out), named for what it does, in the one block of `game.h` that says so.

## What stays on `Game`

Most of what `game.h` declares is one record, run or screen held by value. A rule that needs only
one of those is that type's own: a pet grows itself
(`Pet`), the bracket settles its bouts (`TourneyRun`), the ladder names its next step
(`OperatorWorld`), a fight keeps its pace (`Fight`). What `Game` does with a finished fight
or a walk's event (pay it, log it, save, choose the screen) touches several of them at once
and stays.

`nav_`, `cursor_` and `face_` are the routing `Game` exists to do, and the clocks, the RNG,
the store and the platform probes are its plumbing; they stay.
