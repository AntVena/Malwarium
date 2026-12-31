# Line Move & Passive Identities: design bank

> **What this file is.** How to give a **creature line** (not each species) a distinct combat
> identity: a signature passive + a named attack/defense move track. Every shipped
> line is built this way: their moves, passives, and stacking rules live in
> `src/core/content/content_moves.cpp` / `combat.cpp`, not here. This file is the **design bank**
> for lines not built yet: the grounding a new line's identity must slot into, plus the open items
> for whoever picks the next one up.

---

## 0. How a new line slots into the existing engine

Everything below is written against the **actual current schema**, not a hypothetical one. Key
facts so a new line's identity stays buildable:

- **Moves are a single shared pool, not per-line by default.** `MoveDef`
  (`src/core/content/move_defs.h`) has `id`, `displayName`, `kind` (Attack/Defend), `power`, `channelTurns`, `effect` text, and
  `minStage` (the evolution stage a move unlocks at). `CreatureDef.line` + `MoveDef.line` +
  `moveAllowedForLine()` gate a move to one line while leaving the generic pool open to everyone;
  `quick_jab` is the line-agnostic default every pet starts with.
- **A line's signature ability is a passive hook**, not a stat field: today the per-line passives
  are Ransomware's Ransom Note, Phishing's On the Hook, Trojan's Backdoor,
  and Worm's Shared Resources, each a bespoke check in `combat.cpp`/`game_combat.cpp`. Each gates
  on its own `LinePassive` flag, but for Metamorphic's Polymorph, which reads the wildcard slots a
  kit holds: either shape is fine, pick whichever the passive naturally keys off. A new
  line's passive needs the same kind of gated hook, not a generic field on `Combatant`. Per-line
  passive TUNING constants
  (stage-scaled chances/percentages, floors, caps) live in `src/core/content/content_passives.h`,
  grouped by line, not in `tunables.h`: they only ever move together with that line's move
  magnitudes in the matching `content_moves.cpp` rows.
- **The persistent per-pet stat block** a line's mechanics can key off: `Pet::statPoints`
  (`src/core/model/pet.h`); 0 Power · 1 Defense · 2 Speed · 3 Max-Health, applied in
  `Game::buildPlayerCombatant()`. This is the real 4-stat vocabulary; there is no other RPG stat
  block.
- **Combat state is per-fight and never persists** (wiped every `Combat::begin()`): Health, guard,
  shield pools, stat siphons, stacking buffs. Anything transient a new line invents must follow
  this rule, never touch `Pet::statPoints`.
- **Mods/branch passives are read once, at fight start.** A new line passive that reacts to the
  opponent should evaluate once when `Combat::begin()` builds both `Combatant`s, not re-roll every
  turn.
- **Move-naming has no locked convention** (`src/core/content/CREATURE_NAMING.md` explicitly
  excludes move names). The seeded roster is plain two-word Title Case (`Packet Storm`, `Buffer
  Overflow`); Phishing's names (`Smish-Hook`, `Spear-Strike`) break that on purpose: a stylistic
  branch point, not a mistake to fix.
- **A per-line default-move override doesn't exist yet**: today's default move is the single
  global `quick_jab` for every pet regardless of line. A line wanting its own default needs a
  lookup keyed by `CreatureDef.line`, not a global constant.

---

## 1. Ransomware: a seesaw of Power and Defense

**A line's own passive should be good news for the pet that has it.** The held hit used to land on
the ransomer alone, so the line's biggest moment was a bill. Now both sides take it, each through its
own DEF, and the hold is time to harden in.

**The two stats feed each other, so neither is the dead one.** Power is what a Cipher brace is made
of, and a brace no hit used becomes DEF: toughness later, for a pet that lives. Defense is toughness
now, and whatever it turns away of a collected ransom the rival pays: damage later. Keep that loop
when adding a row. A Cipher brace that went by Defense, or a payout that went by Power, would make
one stat the answer to everything.

**Braces do not answer a collection.** It is the line's mechanic and no swing. When a rival's brace
did count, the payout was often nothing.

**It plays no tricks, and while a ransom is up it will not let you play yours.** The hit that opens a
ransom has one of its owner's trick moves held with it, and neither side can use it until the ransom is
collected. Collecting early hands it back early. There is no second roll: the held hit was the luck,
and a pet that fights by strength alone loses nothing. Using the move would be Metamorphic's ground,
and freezing the rival is a way not to be hit, on the line that wants to be. Screen Locker is
the attack that builds toughness: less than a brace can, and nothing can use it up first.

**Its numbers have not had a balance pass.** That waits until every line's design is settled.

---

## 2. Trojan: the rival lets it in

**A trojan is something the victim lets in, which then does the damage from the inside.** The passive
used to be a chance to hijack a move. Nothing the rival did earned it, nobody saw it coming, and
taking moves already belongs to Metamorphic's wildcards. Backdoor is the
rival's own aggression counted out loud: each trap it springs is a mark, and at three its next attack
hits itself. No roll anywhere in it.

**Attacks take the armour off, traps throw the hit back.** What is thrown goes through the
striker's armour, and so does the blow it turns on itself, so every strip pays twice more later. An
attack that ignored armour would leave its own traps nothing to gain.

**The self-hit is the rival's: its Power, its armour, its riders.** So the scariest rival is the one
it answers best. It works after a wind-up, so a charged blow is a gift.

**What it is weak to is a rival that seldom attacks.** That is meant. The strip carries that fight.

**Beside Ransomware**, which also makes the rival pay: that line builds its own armour and waits for
one payment, this one breaks the rival's and answers each hit as it lands. Keep them apart there.

---

## 3. Worm: an outbreak

**A worm needs nobody's permission.** Its copies used to come only from a cast, and an attack rolled
for one, so without its moves nothing grew. Now every cast leaves one and the swarm makes another
each turn while anything in it is alive. The fight is a race: it spreads, the rival swats.

**Attackers are on the rival, defenders stand in front of the worm.** Where a copy is drawn says what
it does. Attackers bite with their parent and slow the rival, as Morris and Slammer slowed the
machines they landed on. That replaced a worm matching its opponent's speed, which wasted most of
what a player put into Speed.

**More of them is more to swat.** A hit aimed at a copy rolls on through the swarm until it is used
up, so attackers need real Health: at one point each, any hit would clear the board. It never rolls on
into the pet, or a swarm would be no cover.

**The slow is capped by the slots and gives back what is swatted.** A slowed rival swats less, which is
how a winning swarm could run away. It always keeps more than half its turns.

**No bonus is hidden in the mix.** A copy used to be worth more by how many of the other kind stood at
that moment, and nothing on the screen said so.

---

## 4. Phishing: a lie that works until it is found out

**The victim keeps handing things over because it still believes you.** A hit from behind the bubble
hooks the rival, the rival gives up Power on its own turns, and Trust climbs while it does.

**The bubble belongs to the line and not to its moves.** It is up at the bell and grows back by itself.
A bubble only a defend could blow made that defend the first cast of every fight, and left the attacks
nothing of their own to be.

**The attacks work the mark and the defends work on the lie.** An attack raises Trust or takes something
for it, and never hits hard. A defend does something to the bubble now and to every bubble after. None
of them braces: bracing is Ransomware's.

**Power is worth winning and not worth starting with.** If it did nothing for a theft, the answer would
be to train Speed and never Power. If it counted whole, the answer would be to train nothing else. So
Power won in the fight counts whole, and Power walked in with counts a little (`kPhishStartPowerPct`).

**The bubble is a disguise the pet wears and never a decoy beside it.** A body that takes hits in front
of the pet is a Worm's defender. A rival marked for attacking is a Trojan's.

**It is Trojan's opposite.** Trojan wants to be hit, and Phishing to be left alone. So it is at its best
against the quiet rival Trojan has the least answer to.

**All or nothing is what keeps it apart from a Worm**, the other line that builds. A swarm is worn down
and grows back. A con is whole until the bubble breaks and then gone, so the ramp makes thefts bigger
and never adds a body or a hit.

**What was stolen stays stolen.** Losing the Trust is the sting. Taking stats back as well would charge
twice for one mistake, mostly to a pet already losing.

**Only the line's lures multiply.** Trust on every theft would make the deepest generic one the best row
in a Phishing kit.

**The bubble has to outlast a hit or two, or no con ever runs.**

**Safe or paid, and never both.** A rival that cannot break the bubble is no reason to get stronger, so
one mended past the size of a new one pays nothing until it is worn back down. Mending is a choice to
hide.

---

## 5. Metamorphic: the line that is built, and what tuning it will ask

The line ships: creature rows in `creatures/metamorphic/line.h`, a nine-row wildcard track in
`content_moves.cpp`, Polymorph and the source weights in `content_passives.h`, the engine in
`core/model/wild_pool.h` and `core/model/polymorph.h`, and its two mods (Junk Padding,
Mutation Engine) in `content_mods.cpp`. Each of those states its own mechanism, so none of it
is restated here. What belongs in a design bank is the reasoning a code comment has no business
carrying: why the shape is this one, and which dial to reach for first.

**Botnet was the same fantasy, and the Worm had already spent it.** Many machines under one
command is replication: `LinePassive::Replication`, `Combatant::wormReplicas`, and the
bodies-not-actors ceiling below. Metamorphism collides with nothing, because everything it does
happens on the parent, which is also why it needs no new actor in the turn order and stays safe
across a link.

**What bounds the ramp is the KIT, not a constant.** Nothing clamps Polymorph, and the speed
half compounds on purpose: Speed buys actions, actions buy casts, casts buy Speed. The brake
is how much of a kit is wildcard rows: `Combat::pickSlot` draws uniformly over the slots that
are not the last used, so a wild slot fires about its share, and two of four slots is roughly
four absorbed casts in an eight-action fight. That is a player-facing choice, which is where a
bound of this kind belongs.

**Repeats cannot be the brake, and it is worth knowing why before reaching for them.** Against
a Daemon Attack pool of dozens of rows, better than seven casts in eight are new; the effective
pool has to fall under about six before the curve bends at all. The dial that moves
this is `kWildSource*Pct`: weighting the source shrinks the band a roll lands in, where
filtering the pool only shortens a list that was never the constraint.

**Measure it on the LONGEST fight, not the shortest.** The usual warning below is that a
passive gets too few chances to fire; this line inverts it. A gauntlet round or an arena
bracket is where it pops off, and the gauntlet carries Health between rounds, which compounds
it again. That is the intended payoff rather than a case to clamp, but it is the case to put
numbers on first.

### Still open

- **Its own Defend rows, or more generic braces.** The generic pool holds several Attack rows for
  every Defend one, thin enough that the weighted source roll is carrying it, and it is why
  a Defend wildcard pairs only lines that have a defend track.
- **The source weights are the unmeasured number.** `kWildSource*Pct` has never been swept
  against an alternative, and it is the dial with the most reach: it sets how often a roll
  lands in a three-row line band rather than the wide generic one, which is both the repeat
  rate and how often a borrowed passive shows up at all.
- **What IS calibrated:** the line sits inside the roster's existing spread rather than above
  it, and its nine wildcard rows beat the generic roster without beating each other. What that
  leaves untested is the LOCK, which no sweep reaches: the picker is a human pausing the
  fight, so its value has to be judged by playing rather than measured by resolving.
- **A line's Epic has to pay in the currency its tier rewards.** Mutation Engine began as a
  flat attack-power bonus and could not be made worth a slot by raising the number: what leads
  that band takes turns or refuses death, and every percentage-of-damage row there sits at the
  band mean whatever its magnitude. Amplifying the line's own passive is what moved it, which
  is the shape `BackdoorFoothold` and `ReplicaWorthPct` already have. Worth knowing before
  authoring the next line's pair.

---

## Open items for whoever picks this up next

- **A new line's engine hooks are additive, not free**: a shield/absorb pool, a stat-siphon list,
  or a held-damage pool (Ransomware's Ransom Note) each need their own `Combatant` field or hook
  the first time a line needs them; check `combat.h`/`combat.cpp` for what already exists before
  assuming a new primitive is required.
- **A line may add BODIES to the fight, but not ACTORS.** The Worm's replicas
  (`Combatant::wormReplicas`) are the precedent and the ceiling: they are drawn separately, they
  soak attacks aimed at them and they scale their parent's damage, and they never take a turn,
  never roll a move and never enter the speed scheduler. Turn order is the thing a duel's two
  devices reconstruct independently, so a third initiative is a third thing for their RNG streams
  to disagree about. Anything a new line wants on the board should be state the parent owns.
- **A passive that can fire in a DUEL must be decided per TURN, not per incoming hit.** Both
  devices resolve the same seeded fight independently (`core/model/pvp_battle.h`), so anything
  whose roll timing depends on how many actions the opponent's speed buys is a desync risk and a
  fairness problem: Ransom Note's window (`Combat::ransomArmRolls`, rolled once at the ransomer's
  turn-start) is the shape to copy.
- **Budget a passive against how few chances a real fight gives it.** Fights are short and a
  healthy pet often out-speeds its opponent: a Process pet against the softest practice dummy
  takes about two hits in six turns. A trigger gated on "something happened during this one
  turn" therefore misses almost every time it rolls true, and reads as broken. Ransom Note's
  window stays open until it catches a hit for exactly this reason, and
  `test_ransom_note_shows_up_in_pve` pins the resulting rate at that worst case. Give a new
  passive the same measurement before trusting its percentages.
- **Balance numbers for any new line are placeholders until measured**: trigger chances, stack
  caps, siphon percentages, shield multipliers all need a calibration pass against a fresh-level
  fight the way the shipped lines were tuned, not just an internally-consistent ramp.
- **Iconic per-line move VFX** (on the board) is a natural pairing once a
  new line's identity mechanic exists to hang the effect off of: a stack counter or passive
  trigger is usually the right visual hook.
