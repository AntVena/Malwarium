---
name: design-panel
description: Review this device's screens as three designers at once (Susan Kare on icons, Don Norman on controls, Edward Tufte on clutter) and settle their disagreements before changing anything. Use after changing how a screen looks, when asked for a design or UI review, or for the maintenance run's design panel.
---

# The design panel

The method is `docs/MAINTENANCE.md`, *The design panel*. Read that section and follow it; this
file only says how to start and what to hand back.

1. **Scope.** Screens named in the request, else the screens the current change touches, else all
   of them. Include each screen's siblings, because half the findings are one screen differing
   from the rest.
2. **Render.** Build `dump_frame` (`./tools/gates.sh --native`), then `./tools/screens.sh <dir>`.
   For a change, render the commit before it too. Read the contact sheet, then every screen in
   scope enlarged. A state the catalogue lacks needs a scene of its own: do not judge it from code.
3. **Read, then settle.** All three reads first, then the settling table: finding, who raised it,
   what the other two say, and do / ask / leave.
4. **Report** in plain words: what changes and why, what was a false alarm, and any question for
   the owner with a before and after picture. Asked only to review, stop here.
5. **Change** what the panel settled, following `CONTRIBUTING.md`. Bump the entry's "Last run" date
   only when the whole catalogue was in scope.
