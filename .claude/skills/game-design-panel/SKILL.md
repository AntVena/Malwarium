---
name: game-design-panel
description: Review this game's rules as three game designers at once (Mark Rosewater on the player, Soren Johnson on choices and luck, Daniel Cook on loops and rewards) and settle their disagreements before changing anything. Use after changing a reward, a price, a chance or a rule of play, when asked for a game design or balance review, or for the maintenance run's game design panel.
---

# The game design panel

The method is `docs/MAINTENANCE.md`, *The game design panel*. Read that section and follow it; this
file only says how to start and what to hand back.

1. **Scope.** The rule or system named in the request, else what the current change touches, else
   the whole game. Include whatever pays the same reward, because a payout is only too high or too
   low beside another one.
2. **Count.** Presses for each reward, how often each choice wins, how long until a pet left alone
   is in trouble. Measure through `Game` and `Combat` from a scratch program, never by hand.
3. **Read, then settle.** All three reads first, then the settling table: finding, who raised it,
   what the other two say, and fix / ask / leave.
4. **Report** in plain words: what each reader said, what changes, what held up when it was
   checked, and each question for the owner with its numbers and one recommendation. Asked only to
   review, stop here.
5. **Change** what the panel settled, following `CONTRIBUTING.md`. Bump the entry's "Last run" date
   only when the whole game was in scope.
