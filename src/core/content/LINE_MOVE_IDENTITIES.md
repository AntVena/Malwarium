# Line Move & Passive Identities: design bank

> **What this file is.** How to give a **creature line** (not each species) a distinct combat
> identity: a signature passive + a named attack/defense move track. Every shipped
> line is built this way: their moves, passives, and stacking rules live in
> `src/core/content/content_moves.cpp` / `combat.cpp`, not here. This file says what
> each line is *for* (an identity card, then why its design is the shape it is), what a new line has
> to slot into, and the open items for whoever picks the next one up.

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

## The five at a glance

Each line wants something different from its rival, and has one thing it will not do for itself. The
gap is what makes it play its own way, so a new row that fills it costs the line more than it gives.

| Line | "Please..." | Never... | So it has to... |
|---|---|---|---|
| Ransomware | hit me hard | heals or plays tricks | get tougher |
| Trojan | hit me often | makes itself stronger | make the rival weaker |
| Worm | hit the wrong one | does much on its own | keep the swarm alive |
| Phishing | play it safe | hits hard | take what it needs from the rival |
| Metamorphic | take your time | gets to choose which move comes out | learn from whatever turns up |

**The "never" is about a line's own moves.** Any pet can carry common ones to cover its gap, and that is
a choice worth having.

**Using a card.** A new move, mod or ability belongs to a line if it makes what the line *feels like*
happen more often or more plainly, and stays off what another line *owns*. No two lines may want the
same thing from the rival. Change the card first if the idea is better than the card.

**A line's mod adds what the line cannot already do.** A first-hit cut on Phishing, whose bubble takes
the first hit, or Power on a line that grows its own, was worth next to nothing at any size. Judge one
at the level it is first worn, with mods on both pets and one of its own line's on the rival: a good
line mod is competing with other line mods.

---

## 1. Ransomware: a seesaw of Power and Defense

### The card: Brute Force

> "The more you hit it, the angrier it gets. The angrier it gets, the worse it hits you."

- **Feels like:** a grudge with a due date
- **Plays:** defence that turns into offence
- **Wins by:** surviving a bill the rival can't
- **Loses to:** lots of small hits
- **Owns:** braces, lasting armour, delayed damage, locking a rival's trick move until the ransom is paid

### Why it is this shape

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
ransom has one of its owner's trick moves locked with it, and neither side can use it until the ransom is
collected. Collecting early hands it back early. There is no second roll: the held hit was the luck,
and a pet that fights by strength alone loses nothing. Using the move would be Metamorphic's ground,
and freezing the rival is a way not to be hit, on the line that wants to be. Screen Locker is
the attack that builds toughness: less than a brace can, and nothing can use it up first.

**One defend braces, and two work on the ransom.** AES Lockbox is the best brace. RSA Vault makes a held
ransom bigger and Full-Disk Encryption holds it a turn longer, so both raise the stake for both pets. A
ransom is stretched once: a pet that could stretch it every turn would never have to take it. The raise
is a share of the ransom and not of the brace, because braces do not count toward a collection.

**Its numbers have not had a balance pass.** That waits until every line's design is settled.

---

## 2. Trojan: the rival lets it in

### The card: Inside Job

> "You opened it. That's on you."

- **Feels like:** watching someone walk into it
- **Plays:** defence that does the attacking
- **Wins by:** letting the rival beat itself up
- **Loses to:** a rival that rarely attacks
- **Owns:** traps, damage thrown back, stripping armour

### Why it is this shape

**A trojan is something the victim lets in, which then does the damage from the inside.** The passive
used to be a chance to hijack a move. Nothing the rival did earned it, nobody saw it coming, and
taking moves already belongs to Metamorphic's wildcards. Backdoor is the
rival's own aggression counted out loud: each trap it springs is a mark, and at three its next attack
hits itself. No roll anywhere in it.

**Attacks take the armour off, traps throw the hit back.** What is thrown goes through the
striker's armour, and so does the blow it turns on itself, so every strip pays twice more later. An
attack that ignored armour would leave its own traps nothing to gain.

**Attacks have their own way in, and it is the longer one.** Traps alone made the marks, so a kit
without one never opened the door it is named for. A strip that finds nothing left to take is a mark
too. A trap counts from the first turn and an attack only once the armour is gone, so the more a
rival has put into Defense, the more a trap is worth.

**The self-hit is the rival's: its Power, its armour, its riders.** So the scariest rival is the one
it answers best. It works after a wind-up, so a charged blow is a gift.

**No trap is a bigger one of another.** Logic-Bomb throws back the most, Sandbox-Snare bares whoever
springs it, and Killswitch is two marks. The attacks split the same way: Payload-Puncture hits hardest,
and Rootkit-Rupture strips deeper the further in the pet already is. Size alone would retire each move
the day the next one unlocked.

**What it is weak to is a rival that seldom attacks.** That is meant, and an open door waits for an
attack too. The strip carries that fight, and Sleeper-Dropper answers a little of it: it rots now, and
again with a mark if the rival takes a turn without hitting. It keeps the rot because a turn spent only
on something that may never go off is a turn wasted.

**Beside Ransomware**, which also makes the rival pay: that line builds its own armour and waits for
one payment, this one breaks the rival's and answers each hit as it lands. Keep them apart there.

---

## 3. Worm: an outbreak

### The card: Outbreak

> "You missed one."

- **Feels like:** swatting flies while the house fills up
- **Plays:** offence by numbers
- **Wins by:** spreading faster than it gets swatted
- **Loses to:** big hits that clear the swarm early
- **Owns:** clones, slowing the rival

### Why it is this shape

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

**The first move of each kind makes the best copy, and the rest use the swarm.** Mass-Mailer's copies bite
hardest and Host-Squat's take the most. Subnet-Sweep's slow the rival more, Slammer-Burst and Cycle-Leech
are worth more for every copy standing, Swarm-Wall mends them, and Botnet-Bulwark calls the attackers home
as defenders, which gives up the bite and the slow to live through what is coming. When all six only made
copies in three sizes, a full swarm left them nothing to do.

**The slow has a ceiling and gives back what is swatted.** A slowed rival swats less, which is
how a winning swarm could run away. It always keeps more than half its turns.

**No bonus is hidden in the mix.** A copy used to be worth more by how many of the other kind stood at
that moment, and nothing on the screen said so.

---

## 4. Phishing: a lie that works until it is found out

### The card: Confidence Trick

> "It's not stealing if you hand it over."

- **Feels like:** getting away with it
- **Plays:** attacks are lies, defends make the lie better
- **Wins by:** leaving the rival too poor to fight back
- **Loses to:** a rival that keeps breaking the disguise
- **Owns:** the bubble, Trust, theft that grows

### Why it is this shape

**The victim keeps handing things over because it still believes you.** An attack of the line's from
behind the bubble hooks the rival, each one after raises Trust, and the rival gives up Power on its own
turns.

**The con has to be worked.** When any hit could set the hook and Trust climbed by itself, a kit of
common moves did as well as the line's own, and the moves had nothing to do. The bubble is free and the
con is not.

**The rival always gets its swing.** It pays at the end of a turn it really took. A freeze keeps the
bubble safe and stops the payment, so no pairing of a stun and a drain can take away the answer to this
line, which is to hit it hard. Vish-Hold is the same bargain made louder: twice as much next time, and a
reason to break the bubble now.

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

**Getting to the con is what the build is for.** The moves alone leave a young pet thin until Trust has
climbed, and that is left so: Defense and Speed in its points and mods are how a player covers it. A
kit made safe without them would be too safe with them.

**The bubble takes what comes back at the pet as well as what is thrown at it.** A sprung trap, a bitten
copy or a thorn wears it down and can break it, which is the answer a Trojan or a Worm has to this line.
Corruption goes past it, and is the answer to a bubble nobody can break.

**Safe or paid, and never both.** A rival that cannot break the bubble is no reason to get stronger, so
one mended past the size of a new one pays nothing until it is worn back down. Mending is a choice to
hide.

---

## 5. Metamorphic: try it, then put it into practice

### The card: Identity Crisis

> "Whatever you've got, it's got one too."

- **Feels like:** a slot machine that gets better every pull
- **Plays:** offence by variety. You pick two lines for each slot; the fight picks the move
- **Wins by:** lasting long enough to learn, then hitting with all of it at once
- **Loses to:** a quick finish
- **Owns:** borrowed moves, growing from new ones, Chimera Splice

### Why it is this shape

The line ships: creature rows in `creatures/metamorphic/line.h`, a nine-row wildcard track in
`content_moves.cpp`, its dials in `content_passives.h`, the engine in `core/model/wild_pool.h` and
`core/model/polymorph.h`, and its mods in `content_mods.cpp`. Each
of those states its own mechanism. This is why the shape is this one.

**It wants to try things, and not to be somebody.** A payoff for collecting the four lines made every
common move a miss, and taking identities on purpose is nearer to what a phisher would do. So a cast
has one of three jobs:

- **A line's move** is used as it is, and the pet passes for that line.
- **A common move it has not tried this fight** is used as it is, and learned.
- **A common move it knows** may come out as **Chimera Splice**, one hit with everything it has learned
  in it. That is how the line wins.

**A borrowed move stays itself.** Putting what it learned on every hit was tried on paper: every move
became the same one, and nothing could be balanced. So the lessons go into one move.

**One number scales.** Learned, the count of different moves cast this fight, sets how often Chimera
Splice comes and how hard it hits (`kChimeraPctPerMove`, `kChimeraPowerPerMove`). What each lesson is
worth is fixed. Learned also pays Polymorph's growth, so if the two snowball, trim the growth first.

**The hand is what makes a repeat possible.** A grown pet can draw on dozens of common attacks, and
from the whole pool better than nine casts in ten would be new even late in a fight. It is dealt
`kWildHandAttacks` and `kWildHandDefends` at the bell, which also puts a ceiling on Learned.

**One set of pips for every disguise.** Each line move adds one, and the line it is passing for says
what they are: Trust, clones, Backdoor marks, or turns off the next ransom. A change of line carries
them over, so a pet spends in one disguise what it gathered in another. Clones can be swatted, so
that is the disguise that can lose them.

**Botnet was the same fantasy, and the Worm had already spent it.** Everything this line does happens
on the parent, so it needs no new actor in the turn order and stays safe across a link.

**Measure it on the LONGEST fight, not the shortest.** The usual warning below is that a passive gets
too few chances to fire. This line inverts it: a young pet's first Chimera Splice comes around its
twelfth cast, which a short fight never reaches.

### Still open

- **Its own Defend rows, or more generic braces.** The generic pool holds several Attack rows for
  every Defend one, and a Defend wildcard pairs only lines that have a defend track.
- **The LOCK can only be judged by playing.** The picker is a human pausing the fight, and a locked
  slot stops rolling, so it stops learning and stops making Chimera Splices.
- **A line's Epic has to pay in the currency its tier rewards.** Mutation Engine began as a flat
  attack-power bonus and could not be made worth a slot by raising the number. Amplifying the line's
  own passive is what moved it, which is the shape `BackdoorFoothold` and `ReplicaWorthPct` have.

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
