// combat.h: the shared autonomous combat engine.
//
// Battles run themselves: on its turn each combatant ROLLS one of its moves off
// its attack/defend lean (the lean IS the slot mix) and never repeats the same
// move twice in a row. The player acts through the meta layer: the loadout, the
// evolution-unlocked slots, the MODS passives, and ONE Exploit override per
// battle (A+C) that commands the next move and may break the no-consecutive
// rule. Health is transient (resets each fight, never persisted; max scales
// with Stage). Resolution is deterministic from a seed so tests + replays are
// reproducible.
//
// The engine is shared: Sim-Battle (PRACTISE, safe stakes) and EXPL wild
// encounters (live stakes) both drive it. The only difference is the `stakes`
// flag (whether a loss touches Fragmentation).
#pragma once

#include <cstdint>
#include <vector>

#include "core/content/content_crews.h"     // CrewExploitKind: the crew Exploit vocabulary
#include "core/content/content_passives.h"  // kTrojanTrapCap sizes trojanTraps below;
                                             // kPolymorphAbsorbCap sizes absorbed;
                                             // kRansomHoldTurns sizes the ransom countdown;
                                             // kWormReplicaSlots sizes wormReplicas
#include "core/content/defs.h"
#include "core/model/cant.h"                // SigilSet / CantCipher: the scramble rider draws
                                            // the picker in the guardians' tongue
#include "core/model/mod_state.h"           // ModStateSet: the equipped mods' per-fight state

namespace mal {

class ContentRegistry;
class ModSlots;        // MODS: combat passives
class MoveLoadout;    // equipped moves

// The per-fight state of an ARMED crew Exploit: one block on the Combatant, so the crew
// roster (content_crews.h) can grow without widening Combatant. One Exploit at a time;
// re-arming the same kind stacks onto its counter. Transient, wiped with the Combatant
// each fight.
struct CrewExploitState {
    CrewExploitKind kind = CrewExploitKind::None;
    int charges = 0;    // charge-metered kinds (NegateNextHits, PowerByDamageDealt)
    int turns = 0;      // duration-metered kinds (DeathSaveRally)
    // The three metering shapes: charge, turn, and STICKY (being the armed kind is the
    // whole condition).
    bool armed(CrewExploitKind k) const { return kind == k && charges > 0; }
    bool ticking(CrewExploitKind k) const { return kind == k && turns > 0; }
    bool holds(CrewExploitKind k) const { return kind == k; }
    // Whether the armed Exploit still has anything left to do: the combat screen's
    // readout asks this, so a spent Exploit stops showing without clearing `kind`.
    bool live() const {
        return kind != CrewExploitKind::None &&
               (charges > 0 || turns > 0 || crewExploitIsSticky(kind));
    }
    // The number beside the tag: whichever counter this kind meters out of, and 0 for a
    // sticky kind, which crewExploitLabel then renders without an "xN".
    int count() const { return charges > 0 ? charges : (turns > 0 ? turns : 0); }
};

// An Exploit as OFFERED to a fighter: the name it is announced under, the mechanic, and
// the one number that mechanic meters. A combatant carries one it may fire on its own
// initiative (`autoExploit`) as well as one a human may commit from the picker
// (Combat::openOverride). The player's comes from their crew (content_crews.h); an AI's is
// rolled by whatever built the fighter. label == nullptr means "no Exploit".
struct CrewExploit {
    const char* label = nullptr;
    CrewExploitKind kind = CrewExploitKind::None;
    int magnitude = 0;
};

// A move the Ransomware line is holding hostage. Once the Cipher stack is FULL, the next
// brace stops merely absorbing: it SEIZES the attack that hits it, and the pet swings that
// move from the seized slot until the ransom comes due and it hands it back. The line's
// wall becomes its win condition, in the line's own vocabulary.
//
// The seized move goes into `Combatant::moves` in place of the brace, so the roll, the
// Exploit picker and the readouts all see it without learning what a seizure is.
// `heldFollow` parks the chain step: what was seized is a payload, not the toolkit around
// it, so a seized chain entry commits no follow-up.
struct RansomSeizure {
    bool armed = false;                   // a full Cipher stack met a live ransom
    int slot = -1;                        // which of the pet's own slots is occupied
    const MoveDef* heldMove = nullptr;    // ...and what is waiting to come back to it
    const MoveDef* heldFollow = nullptr;
    bool holding() const { return heldMove != nullptr; }
};

// One live copy a Worm has replicated into a replication slot (Combatant::wormReplicas).
// Not a Combatant: a replica never takes a turn, rolls a move or enters the speed
// scheduler. It is a piece of its parent's state that happens to be drawn separately. A
// third actor with its own initiative would be a third thing for a linked duel's two RNG
// streams to disagree about (core/model/pvp_battle.h).
//
// So a replica does two things: it SOAKS an attack aimed at it (wormTargetWeights) and, if
// an attacker, PILES onto its parent's swings (wormReplicaDamage). Transient, per-fight.
struct WormReplica {
    bool defender = false;  // spawned by a Defend move (soaks); else an attacker (piles on)
    int health = 0;
    int maxHealth = 0;
    // An attacker's damage per parent swing, banked whole at spawn; 0 on a defender. The
    // parent's attack lean and the defenders standing at that moment are already in this
    // number (wormAttackerDamage), so nothing afterwards moves it.
    int attack = 0;
};

// One wildcard slot's draw pool (MoveDef::drawLineA/B), resolved when the Combatant is
// built so the turn engine never needs a registry.
//
// Three bands in one vector: `rows` holds the generic entries first, then line A's, then
// line B's, cut by the two indices below. Two integers per slot instead of three
// allocations. The roll picks a band by weight, then an index inside it
// (content_passives.h). Each line's passive flags ride along from the same registry read,
// which is what lets a cast GRANT them without Combat looking a line id up. An unknown line
// contributes no rows and its weight falls back to generic.
struct WildPool {
    std::vector<const MoveDef*> rows;
    int genericEnd = 0;              // rows[0, genericEnd):        the shared roster
    int lineAEnd = 0;                // rows[genericEnd, lineAEnd): line A's track
                                      // rows[lineAEnd, size):       line B's track
    LinePassives passivesA = 0;
    LinePassives passivesB = 0;
    // What this slot rolled on its last turn: the move the picker's LOCK band offers.
    // Null until the slot has fired once: an operator locks something they SAW.
    const MoveDef* lastRolled = nullptr;
    bool empty() const { return rows.empty(); }
};

// A combat participant. moves[0] is always the innate DEFAULT (so a pet is never
// actionless); moves[1..] are the unlocked equipped slot moves. Mod
// passives (Firewall / Clock-Speed / RAID Mirror) ride on the player side.
struct Combatant {
    const char* name = "";
    const char* spriteName = "";  // SPR_PET_* idle frame reused for the combatant
    bool isSwarm = false;         // no sheet: drawn as a flock (CombatEnemy::isSwarm)
    int diffPips = 0;            // UI_DIFFICULTY_PIPS (enemy); 0 = player row
    int level = 0;                // carried from CombatEnemy (0 unless hasLevel)
    bool hasLevel = false;        // false = unranked: combat screen shows "???"
    int maxHealth = 0;
    int health = 0;
    // The pet's own base Health (the stage body, leaned by the care branch), before mods
    // and levels: max-Health points are a percentage of this (healthBody). 0 on a fighter
    // not built from a pet, whose whole Health stands in.
    int bodyHealth = 0;
    // Initiative (Clock-Speed Boost raises it). FLOAT because a Phishing siphon steals a %
    // of CURRENT speed, which int arithmetic truncates to 0 once speed nears the floor.
    float speed = 0;
    int powerMultPct = 100;     // attack-power lean (Good/Bad branch)
    int basePowerMultPct = 100; // powerMultPct at fight start, after the gamble roll; the
                                // combat screen diffs the live lean against it to show a siphon
    float baseSpeed = 0;        // speed at fight start, diffed the same way
    int fragMultPct = 100;      // loss-Frag multiplier (Bad-branch hook)
    int enemyDamageMultPct = 100;  // wild-encounter offense buff (challenge pass);
                                    // 100 = neutral (player + bosses + Sim dummies)
    std::vector<const MoveDef*> moves;

    int defenseMultPct = 100;   // scales DEFEND-move brace magnitude (Defense stat +
                                // Cipher scaling); 100 = neutral (enemies, Sim).

    // Line identity: what move affinity matches on. Read once at fight start, same
    // timing as MODS.
    Stage stage = Stage::BootSector;
    const char* line = nullptr;
    // The passives that line carries, resolved off its row once at build time
    // (makePlayerCombatant), which is why the turn engine never names a line. Empty for a
    // combatant with no line. Always set through setLine(): the id and the flags are two
    // halves of one fact and must not be able to disagree.
    LinePassives linePassives = 0;

    // Adopt a line (the id and the passives its family row carries) in one call. An
    // unknown or null line clears both.
    void setLine(const ContentRegistry& reg, const char* lineId);

    // The creature this combatant IS, when it is one: the fight reads its authored clips
    // (CreatureDef::clips) to pose the sprite. A borrow; a registry row outlives any fight.
    // Null for a combatant built from a sprite-named spec (makeEnemyCombatant), which the
    // combat screen draws on row 0, the single row every stand-in sheet ships.
    const CreatureDef* creature = nullptr;

    // Equipped MOD passives, keyed by the ModEffect that declares them (mod_state.h).
    // Effects that only move a base stat (PowerPct, MaxHealth, …) are already folded
    // into the fields above by makePlayerCombatant; this holds the ones that stay live
    // for the fight: caps, thresholds, one-shots.
    ModStateSet mods;

    // Transient defend state. The Defence investment tiers are resolved once by
    // applyLevelStatPoints, and are 0 for any fighter that has not committed to the stat.
    int pierceResistPct = 0;    // Defence T1: cuts an incoming attack's own armorPiercePct
    // % of an unspent brace that carries to the next hit. Every fighter starts on the
    // baseline (enemies included, hence the default); Defence T2 adds to it.
    int braceRetainPct = kBraceRetainBasePct;
    int backscatterPct = 0;     // Defence T3: % of what this wall absorbs, dealt back

    // --- The other three stats' investment tiers ------------------------------- Same
    // shape and the same single applier (applyLevelStatPoints): every one of these is
    // 0/false on a fighter that has not reached the rung, so the fight code reads them
    // unconditionally and a pet with nothing invested pays nothing to check. Resolved off
    // TOTAL points (the earned ones plus an Epic dish's off-level grant), because both
    // count the same (core/model/stat_tiers.h).
    int piercePct = 0;          // Power T2: innate armour pierce, in the mods' currency
    int guardSmashPct = 0;      // Power T3: % of a target's brace this fighter's hits skip
    // Speed T1. Armed at build and spent on the FIRST landed hit of the whole fight, by
    // whoever lands it: Combat tracks that first hit (one per fight), so this flag only
    // says this side holds the multiplier.
    int firstStrikeMult = 1;
    // Speed T2, the catch-up rung, banked as its INPUT rather than its answer: whether it
    // pays depends on the OPPONENT's Speed points, so it cannot be resolved while a
    // Combatant is being built alone. applySpeedRivalry reads this off both sides once
    // they stand together. The rung's threshold lives only in levelSpeedUnderdogBonus, so
    // it is not copied here.
    int speedPoints = 0;
    // Speed T3, read live rather than folded into `speed`: it is a function of CURRENT
    // Health and has to be re-asked every time the scheduler deals an action
    // (effectiveSpeed). 0 = not earned.
    int adrenalinePerStep = 0;
    int scrubPct = 0;           // Health T3: % of BASE Health healed at this fighter's turn start
    int ownHealthDamagePct = 0; // Health T2: % of own max Health added to each damaging hit
    int defense = 0;            // DEF rating (Firewall Patch / TPM Chip / levels): hits
                                // land at defendedDamage(dmg, defense); may go negative
    int baseDefense = 0;        // defense at fight start; the third live stat LEAN,
                                // with basePowerMultPct and baseSpeed
    bool mirrorFired = false;   // set the turn a hit is fully negated (a brief flash);
                                 // also suppresses every one of that attack's riders
    bool poolAbsorbedHit = false;  // set the turn an Obfuscation pool swallowed a hit WHOLE.
                                 // Suppresses the CONCUSSIVE riders (stun, scramble) (the
                                 // bubble stopped the impact), but never the DoT, which is
                                 // corruption and the counter to an unbreakable bubble
                                 // (its ticks bypass the pool too, resolveTurn). Distinct
                                 // from mirrorFired: that one means the hit did not
                                 // happen, this one means it did and the pool paid for it.
    bool itemShield = false;    // Backup Drive's timed buff: a DEATH-SAVE, not a hit
                                 // negator: every hit lands in full and the drive is read
                                 // only once the pet is down (restoreFromBackup). Armed by
                                 // the Game off an item buff, so it lives here rather than
                                 // in `mods`, which the mod table owns
    // What the drive DID, held for the rest of the fight. Game reads it at the end: any
    // value but None burns the buff's save-side timer early. One field rather than a
    // fired/worked pair, so "spent but didn't work" cannot disagree with itself.
    enum class BackupUse : uint8_t {
        None,          // no drive was armed, or it was never needed
        Restored,      // spent, and the pet got back up
        Overwhelmed,   // spent, and half of max still wasn't enough: the pet went down
    };
    BackupUse backupUse = BackupUse::None;
    // The armed crew Exploit (see CrewExploitState). Its charges are spent BEFORE the RAID
    // Mirror mod, so that one-shot stays held for after they run out. Armed either by a
    // human at the picker (commitOverride) or by this side firing its own (autoExploit):
    // both paths converge on one applier.
    CrewExploitState crewExploit;

    // --- The Exploit this side fires on its OWN initiative ------------------------ What
    // a fighter with nobody at the buttons carries: a rolled Exploit plus the moment it
    // commits. The TOURNAMENT arena is what has these; every other PVE enemy leaves
    // `autoExploit.label` null and never draws for it. Firing costs the turn, as a
    // player's Exploit use costs the move they forced, which also gives it a beat on the
    // combat screen.
    CrewExploit autoExploit;
    // The Health it waits for, as a % of its own max: 100 fires on its first turn, 30 waits
    // for real trouble. Checked on this side's own turn, so a fighter killed first never
    // gets to spend it.
    int autoExploitAtHealthPct = 100;
    // When set, the OPPONENT reaching that Health fraction fires it too, "when anyone is at
    // half", for an Exploit meant for the middle of the fight.
    bool autoExploitEitherSide = false;
    bool autoExploitFired = false;
    int guard = 0;              // pending mitigation from a defend move (one-shot)
    // Poisoned data (MoveDef::poolRetaliateDot): what a strike on this pet's live bubble
    // plants on the striker. Armed by the pool cast, and read on the attack path.
    int poolDotDamage = 0;
    int poolDotTurns = 0;
    int shieldHp = 0;           // Obfuscation shield pool (Phishing): a poolable
                                // second health bar; absorbs before real Health, stacks
                                // on recast, pops when overrun. Transient (per-fight).
    int dotPerTurn = 0;            // active DoT on this combatant: damage per turn-start...
    int dotTurnsLeft = 0;          //   ...for this many more turn-starts (0 = none)

    // Line-move stacking buffs (transient, wiped each fight). Lockout-track hits
    // grow stackPowerBonus (added to the effective attack mult); Cipher-track casts
    // grow stackDefenseBonus (added to the DEF rating the attack path mitigates with).
    int stackPowerBonus = 0;
    int stackDefenseBonus = 0;

    // Feeding-frenzy combo (Combat::applyEffect): phishStreak counts this combatant's run
    // of steal-attack casts made with the bubble up; phishComboBonus is the flat damage
    // those casts have permanently banked this fight. Unlike stackPowerBonus it is flat,
    // uncapped, and grows by the run length itself. Casting the bubble holds the run (the
    // line turns on whether the bubble is up), and swinging while exposed breaks it.
    int phishStreak = 0;
    int phishComboBonus = 0;

    // High-water mark of shieldHp since the pool last popped, driving the frenzy lean
    // in Combat::chooseMove (content_passives.h sizes it). Ratchets up as the bubble is
    // stacked and is cleared ONLY when the pool is overrun, never when it merely shrinks.
    int phishShieldPeak = 0;

    // STUN (a landed hit's lockTurns rider): set ON THE VICTIM. While
    // lockedTurnsLeft > 0 the victim burns its turn doing nothing, then it lifts.
    int lockedTurnsLeft = 0;
    // ...and what a landed one leaves behind: one resist point per turn it froze, shed one
    // per turn this fighter gets to act (Combat::resolveTurn). The next stun rolls against
    // the pile (Combat::stunLands), so being chain-stunned buys the way out of it.
    int lockResist = 0;
    // The resistance this fighter never sheds below: a BOSS stands on it (kBossLockResist),
    // so a stun on one is a roll from the first cast and cannot be chained for free.
    int lockResistFloor = 0;
    // Standing stun-resist RATING, on the same curve the banked points roll against
    // (stunLandPct). Paid by max-Health investment (kLevelHealthStunResistPerPoint); never
    // shed, and read from the first stun of the fight.
    int stunResistRating = 0;

    // SCRAMBLE (a landed hit's scrambleTurns rider). Set ON THE VICTIM, and the only
    // rider that costs the PLAYER rather than the pet: while it holds, the A+C picker's
    // rows are reordered and drawn in the Cant, so a row this pet cannot read is a row it
    // cannot pick (Combat::overrideRowLabel / overrideRowLegible). The fight itself is
    // untouched (the auto-battle keeps choosing and swinging), so a scramble takes
    // control of the move choice and leaves the turn. Counter is ModEffect::ScrambleWard.
    int scrambleTurns = 0;

    // Ransom Note (Ransomware passive): all three live on the ransomer (the pet that
    // owns the passive). `ransomArmed` is re-rolled at the start of every one of this
    // side's turns (Combat::ransomArmRolls) and holds for the window until its next
    // turn; while it's up, incoming hits divert their damage into `ransomPool` and reset
    // `ransomTurnsLeft` to kRansomHoldTurns. The countdown ticks one per turn of THIS
    // side (not per incoming action), and the pool lands whole when it hits 0. Transient
    // (per-fight), like every other combat field here.
    int ransomPool = 0;
    int ransomTurnsLeft = 0;
    bool ransomArmed = false;
    // The seizure half of the same passive (see RansomSeizure). Lives on the RANSOMER too.
    RansomSeizure ransomSeizure;

    // Trojan traps (Trojan line): a stack of armed Trojan Defend moves. Each incoming
    // enemy attack TRIGGERS the top trap (evasion + rebound + armor-rot, applyEffect);
    // armed traps also raise this side's Execution-Override hijack chance
    // (execOverrideChance). Transient (per-fight); only ever set on a Trojan pet.
    const MoveDef* trojanTraps[kTrojanTrapCap] = {};
    int trojanTrapCount = 0;

    // Worm replicas (Worm line): the live occupants of this side's replication slots,
    // spawned by its own moves' replicaSpawnPct (see WormReplica above for what one is
    // and what it can do). Packed: a replica killed by a redirected hit is swapped out
    // and the count drops, freeing its slot for the next spawn. Transient (per-fight);
    // only ever non-empty on a Worm pet.
    WormReplica wormReplicas[kWormReplicaSlots] = {};
    int wormReplicaCount = 0;

    // Per-fight turn state (no-consecutive + channel wind-up).
    int lastMoveIdx = -1;
    int channelMoveIdx = -1;    // mid-channel move (-1 = not channelling)
    int channelLeft = 0;        // turns until the channel detonates

    // --- Metamorphic: the wildcard pools, and what has been absorbed ----------------
    // One pool per SLOT (parallel to `moves`, like chainFollow), because each wildcard row
    // names its own pair of lines. A kit holding two of them is holding two different
    // pools, and merging them would quietly hand every row the union of what its neighbour
    // reaches. A slot whose move is not a wildcard leaves an empty pool, which is also what
    // makes `wildPools` safe to index with any moveIdx.
    std::vector<WildPool> wildPools;

    // POLYMORPH's memory: the distinct moves this fighter has cast, which is all the
    // passive asks. A fixed array rather than a set because a fight must not reach the
    // heap; past the cap a cast simply stops being recorded and stops paying.
    const MoveDef* absorbed[kPolymorphAbsorbCap] = {};
    int absorbedCount = 0;
    // The other axis, and what Mutation Engine (ModEffect::PolymorphEffectPct) pays on:
    // which distinct effect KINDS this fighter has cast, as a bitmask (moveEffectMask).
    uint32_t effectsSeen = 0;
    // Whether this fighter plays the metamorphic game at all: set when any slot holds a
    // wildcard row. The passive gates on this rather than on a line id, so the engine never
    // learns a line's name and a pet equipping none of the line's rows runs no passive.
    bool polymorphic = false;

    // Chained moves (MoveDef::chainNextId). Parallel to `moves`: chainFollow[i] is the
    // step slot i hands off to, or nullptr for an ordinary move. Resolved once when the
    // Combatant is built (resolveChains) so the turn engine never needs a registry.
    std::vector<const MoveDef*> chainFollow;
    // The slot whose follow-up step is COMMITTED to this fighter's next turn, or -1. It
    // bypasses the move roll the way a channel does, so the step lands on the very next
    // turn; a chain waiting for a second random roll would almost never complete. Cleared
    // by an Exploit override or death, after which the pet just rolls the entry again.
    int chainSlot = -1;

    // Backup Drive's death-save (itemShield): burn the armed drive and add half of max
    // Health back. Called from one place, Combat::checkOutcome, on a combatant just judged
    // overwhelmed, so it reads state and knows nothing about what put the pet there. Half
    // of max does not guarantee survival: a deep enough hole still leaves it under 0. Only
    // Game::buildPlayerCombatant arms one, so this is a no-op on every enemy.
    void restoreFromBackup();
};

// Prowlware's multiplier for `moves[moveIdx]`: the rank of that move's Attack power among
// the DISTINCT Attack powers in `moves`, ascending, ties sharing a rank. 0 for a Defend
// move or an out-of-range slot, so a kit with one attack tier pays nothing; the mod
// rewards a power spread.
int attackPowerRank(const std::vector<const MoveDef*>& moves, int moveIdx);

// --- Worm replication, the pure half ------------------------------------------------
// Total functions of a Combatant's own replica array, so the balance they encode is
// assertable without resolving a fight.

// How many of `c`'s live replicas play the given role.
enum class ReplicaRole : uint8_t { Attacker, Defender };
int wormReplicaCount(const Combatant& c, ReplicaRole role);

// Whether `m`'s only contribution is the one-shot `guard` brace: a Defend row that pools a
// shield, arms a trap, spawns a defender or stacks the Cipher cut is worth a turn whatever
// the brace situation. `guard` is one-shot and discards overkill, so re-casting a pure
// brace onto a live one buys nothing, and Combat::chooseMove re-rolls off it.
bool braceOnlyDefend(const MoveDef& m);

// The odds a stun rider aimed at `c` right now would freeze it: 100 while it holds no lock
// resistance, then the Defence curve over kLockResistRatingPerPoint per banked point plus
// its standing stunResistRating, never below 1. The combat screen reads out what
// Combat::stunLands rolls against.
int stunLandPct(const Combatant& c);

// The Phishing pool siphon, 0..kPhishPoolSiphonMaxPct: what the LIVE Obfuscation pool adds
// to this pet's two bubble-gated steals, as a percentage of their authored value. Scaled
// against the stage body, so a bubble worth a whole body doubles the bite. 0 with no bubble
// up. This is the line's conversion from defence to offence: the bubble sizes what it takes.
int phishPoolSiphonBonusPct(const Combatant& c);

// The Phishing frenzy lean, 0..kPhishFrenzyLeanMaxPct: how strongly an over-stacked
// Obfuscation bubble pushes `c` off bracing and onto biting (Combat::chooseMove re-rolls
// Defend picks against it). 0 until a shield has been pooled past max Health.
int phishFrenzyLeanPct(const Combatant& c);

// What one ATTACKER is worth at the moment it spawns: its share of the move that made it,
// times the parent's attack lean, times the defenders already standing (floored at
// kWormReplicaMultFloor). The cross-multiplier is read only here, so spawn order matters:
// defenders first makes later attackers stronger, and attackers first keep their base
// value.
int wormAttackerDamage(const Combatant& parent, int movePower, int pct);

// The damage `c`'s ATTACKER replicas add to one of its parent's swings: the sum of what
// each banked when it spawned.
int wormReplicaDamage(const Combatant& c);

// A DEFENDER's Health at spawn: `pct` of the parent's maxHealth times the live ATTACKER
// count (same floor). Banked, because a defender's Health is chipped down and cannot be
// recomputed after a hit.
int wormDefenderHealth(const Combatant& parent, int pct);

// The per-target draw weights an incoming attack picks its victim from: index 0 is the
// PARENT and index 1+i is replica i, so the vector is always 1 + c.wormReplicaCount long.
// Weights come from content_passives.h.
std::vector<int> wormTargetWeights(const Combatant& c);

// The GRUDGE, 0..kLedgerGrudgeMaxPct: how much Extortion Ledger's power bonus is scaled by
// what this pet holds unsettled, as a percentage of that bonus. Measured against the stage
// body, so it says how DEEP the pool is rather than how levelled the pet is.
int ledgerGrudgePct(const Combatant& c);

// --- Polymorph, the pure half ---------------------------------------------------------

// Has `c` already cast `m` this fight? The whole of what the passive asks, and the reason
// `absorbed` is a list rather than a counter.
bool polymorphHasAbsorbed(const Combatant& c, const MoveDef* m);

// Record `m` as cast and pay for it, if it is new to `c` and `c` plays this game at all.
// Returns true when it actually paid, which the combat screen's popup reads.
//
// The payout MUTATES the fighter's live stats rather than being derived on read: begin()
// captures basePowerMultPct/baseSpeed/baseDefense and the stat panel draws
// live-against-base, so moving the real field is what makes an absorbed stack visible.
// max-Health could not be derived in any case: a pool being chipped cannot be restated.
bool polymorphAbsorb(Combatant& c, const MoveDef* m);

// Pay `points` stat points' worth in `kind`'s currency: Attack buys Power and Speed,
// Defend buys Defense, brace magnitude and max-Health. The one place Polymorph and its
// amplifier spend, so a mod that adds to the passive cannot drift from what the passive
// itself pays.
void polymorphPay(Combatant& c, MoveKind kind, int points);

// Which distinct EFFECT KINDS `m` carries, as a bitmask: one bit per rider a row can
// declare, so two plain-damage moves share a mask of 0 while one loaded row sets several
// bits. The axis Mutation Engine pays on, deliberately not the one Polymorph counts: a kit
// of plain swings feeds the passive and feeds the mod nothing. Derived from fields a row
// already declares, so no table has to be kept in step with the roster. The steal track
// spends a bit per STAT, a Speed siphon and a max-Health siphon being different things.
uint32_t moveEffectMask(const MoveDef& m);

// How many distinct effect kinds `c` has cast this fight: popcount over effectsSeen.
int polymorphEffectCount(const Combatant& c);

// Which row a wildcard slot casts this turn: `roll` is the caller's own rng draw, taken
// once, and the bands are weighted by content_passives.h's kWildSource*Pct. Returns nullptr
// for an empty pool, which the caller reads as "cast the wildcard row itself". Pure, so
// both devices of a duel drawing the same number land on the same row.
const MoveDef* wildPick(const WildPool& pool, uint32_t roll);

// The passives a cast of `m` grants, given the pool of the slot that cast it: line A's
// flags if `m` belongs to line A, line B's if it belongs to line B, and none otherwise.
// A string compare against two ids rather than a registry lookup, which is what keeps the
// grant on the cast path without Combat learning what a registry is.
LinePassives wildBorrowedPassives(const WildPool& pool, const MoveDef* m);

// Resolve `roll` (the caller's own rng draw) against wormTargetWeights: -1 for the parent,
// else the index into c.wormReplicas that eats the hit. Pure, so the same roll names the
// same victim on both devices of a duel.
int wormTargetPick(const Combatant& c, uint32_t roll);

// Enemy archetype spec: what the engine needs to build an enemy Combatant.
// Sim-Battle Dummy tiers use it now; sector malbeasts reuse the shape for EXPL.
struct CombatEnemy {
    const char* name;
    const char* spriteName;             // SPR_PET_* reused for the enemy frame
    int diffPips;
    int maxHealth;
    int speed;
    std::vector<const char*> moveIds;   // resolved against the registry
    bool isWild = false;                // EXPL wild malbeast → the challenge buff
                                        // (kWildEnemy*Pct) applies; bosses/Sim don't
    // The one move that is THIS creature's, whatever depth it was met at. Beside moveIds
    // rather than in it because the depth ladder REPLACES that list (applyWildSubAreaRamp),
    // so a kit written into the row would survive only the shallowest sub-area. A win
    // teaches out of the beaten enemy's whole kit (rollEnemyMoveDrop), so
    // a signature is the legible reason to hunt one creature over another; being generic
    // (MoveDef::line null) it drops to whatever the player hatched.
    const char* signatureMoveId = nullptr;
    // The other two of the four stats a PET levels. Here, beside the signature, so a
    // roster row can state a body that leans into them (kWildRoster) without spelling out
    // the fields below. The defaults are the neutral values.
    int powerMultPct = 100;             // attack lean, same units as Combatant's
    int defense = 0;                    // DEF rating, same units as Combatant's
    int level = 0;                      // a ladder enemy's band centre until
                                        // applyLevelBand moves it; drives wildWinXp
    bool hasLevel = false;              // false = unranked: the combat screen shows "???"
    // This fighter has NO SHEET and is drawn as a flock instead (FX_SWARM,
    // core/render/swarm.h). An area GUARDIAN is the only thing that sets it: it is not
    // shaped like the creatures the pet has met, and borrowing a pet's frame for it made
    // the thing that has been watching a network for years appear as somebody's dog.
    // `spriteName` is null on such a row, and every draw path already treats a null sheet
    // as an empty standard seat, so this says which of those empties is a creature.
    bool isSwarm = false;
    // The lock resistance this fighter starts on and never sheds below
    // (Combatant::lockResistFloor). Bosses set it; everything else fights at 0.
    int lockResist = 0;
};

// A NEW FIELD GOES AT THE END OF THAT STRUCT, always. The malbeast rows are authored as
// POSITIONAL aggregate initialisers (combat_factory.cpp's kTier1/kTier2/... tables, which
// run out to `signatureMoveId`), so a field spliced into the middle silently re-points
// every value after it at the wrong member, and a `const char*` landing on a `bool` is a
// legal conversion, so the compiler has nothing to say about it.

// An item offered in the Exploit picker's USE-ITEM section.
// The Game builds these from the live inventory (items with combatHeal>0) when the
// picker opens; Combat applies the Health patch itself (it's combat state) and
// reports the committed id back so the Game can consume the stack + apply the
// item's own out-of-combat effect. Pointers are borrowed content ids (not copied).
struct OverrideItem {
    const char* id;      // stable content id
    const char* label;   // display name for the picker row
    int heal;            // transient combat Health restored on use
};

// The BANDS of the Exploit picker, in the order their rows sit in the flat list, so a
// band's rows are one contiguous run and every flat index Combat::commitOverride reads
// falls inside exactly one of them. Bands are a navigation level because the item and lock
// bands are unbounded. One flat list on a ten-row screen would bury the short bands behind
// the long one.
enum class OverrideBand : uint8_t { Move, Item, Lock, Crew };
constexpr int kOverrideBands = 4;

// Hard ceiling on the picker's flat row count, and the size of the scramble's permutation
// array. Above what any fight builds (kMaxMoveSlots moves + the combat-usable stacks + the
// metamorphic locks + one crew row), so it bounds the array rather than the list: a picker
// longer than this simply is not permuted past the ceiling, which degrades to plain order
// rather than to a wrong one.
constexpr int kOverridePickerMaxRows = 32;

// Combatant::scrambleTurns' "for the whole fight" sentinel: what the DARKWEB CRAWL sets,
// where the scramble is part of the zone instead of a landed rider. A sentinel and not a
// large count, because a large count is a guess about how long a fight runs and this is
// not a guess.
constexpr int kScrambleWholeFight = -1;

// The band's own name: the level-1 row, and the header over its rows at level 2.
const char* overrideBandName(OverrideBand b);

// A Worm replica destroyed by the turn that just resolved. Replicas are packed out of
// Combatant::wormReplicas the instant they die, so without this trace the death would leave
// nothing on screen. Enough for the combat screen to play the glyph's dissolve frames over
// the freed slot. Overwritten by the next resolved turn, never accumulated.
struct WormKill {
    bool happened = false;
    bool onPlayer = false;   // whose board lost the copy (Combat's slot, not the seat)
    bool defender = false;   // which of the two glyphs dissolves
};

// A ransom seizure that happened on the step just resolved: the screen's cue to play the
// seizing pet WORKED UP. One-turn lifetime, like WormKill.
struct Seizure {
    bool happened = false;
    bool onPlayer = false;   // whose pet seized (Combat's slot, not the seat)
};

// Which of Combat's two slots is acting. The slot, not the seat: in PvP each device is
// the Player of its own Combat.
enum class Side : uint8_t { Player, Enemy };
constexpr Side opposite(Side s) { return s == Side::Player ? Side::Enemy : Side::Player; }

class Combat {
public:
    enum class Stakes { Live, Safe };       // live = +Frag on loss; safe = nothing
    // Draw: the turn limit (kCombatTurnCap) called the fight with both sides on exactly
    // the same share of their own max Health. Every other called fight is a Win or Lose.
    // Recorded as its own result, but every consequence reads it as a LOSS (lostOrDrawn):
    // nobody earns a win by surviving to the clock.
    enum class Outcome { Ongoing, Win, Lose, Fled, Draw };

    // Build a battle. The enemy always resets to full Health, and so does the player
    // unless `carryPlayerHealth >= 0`: the boss-gauntlet carry, where consecutive rounds
    // run with no heal between. `seed` makes resolution deterministic. `opener` decides
    // who acts first: by speed, or the enemy outright (the failed-flee penalty).
    enum class Opener : uint8_t { BySpeed, Enemy };
    void begin(const Combatant& player, const Combatant& enemy, Stakes stakes,
               uint32_t seed, Opener opener = Opener::BySpeed,
               int carryPlayerHealth = -1, int exploitUses = 1);

    // Advance one action beat (one actor's turn). No-op once resolved or while the
    // override picker is open (the fight pauses for the human). Returns true if a
    // turn actually resolved.
    bool step();

    // The A+C Exploit override. N uses per battle --------
    // The rows are one flat list in band order (OverrideBand): the player's moves
    // first, then any combat-usable items the Game supplied, then the metamorphic LOCK
    // rows, then the crew Exploit row (if any). A pick < moveCount forces that move; a
    // pick inside the item band uses that item; a lock row freezes its slot; the last
    // row fires the crew Exploit. Committing any of them spends one Exploit use.
    //
    // A commit reads the flat index, but the cursor walks differently: the picker is
    // two levels (overrideAtBands below), and `overridePick` names the row under the
    // cursor at both of them.
    bool overrideReady() const { return overrideUsesLeft_ > 0; }
    int overrideUsesLeft() const { return overrideUsesLeft_; }
    int overrideUsesTotal() const { return overrideUsesTotal_; }
    bool overrideOpen() const { return overrideOpen_; }
    // open: does NOT spend. `crew` defaults to "no crew" (no extra row). `sigils` is
    // what the pet can READ of the Cant (core/model/cant.h), only consulted while a
    // scramble holds, and 0 is the default for callers with no Cant (tests, the arena's
    // fighters).
    void openOverride(std::vector<OverrideItem> items = {}, CrewExploit crew = {},
                      SigilSet sigils = 0);
    // Is the picker currently scrambled: i.e. is the player wearing the rider?
    bool overrideScrambled() const { return player_.scrambleTurns != 0; }
    // The REAL flat row a display position names. Identity unless a scramble holds, in
    // which case rows are permuted WITHIN each band: crossing a band boundary is what the
    // band level is for, so a permutation across one would be lying about the list's
    // shape rather than hiding its order.
    int overrideRealRow(int displayRow) const;
    // The label for a display row, written into `buf`: plain normally, enciphered while a
    // scramble holds. Combat owns this rather than the screen because the screen would
    // otherwise have to re-derive which of the four bands a row came from in order to
    // know what to encipher.
    const char* overrideRowLabel(int displayRow, char* buf, size_t n) const;
    // Can the pet READ that row? Always true unscrambled. While scrambled, true only if
    // every letter of its label is a sigil this device knows: the cursor skips a row it
    // cannot read and B refuses it.
    bool overrideRowLegible(int displayRow) const;
    // How many display rows the picker's illegible ones amount to, for the header count.
    int overrideRowsHeld() const;
    // Total flat rows across every band: what the permutation is built over.
    int overrideRowCount() const;
    void cycleOverride();       // A inside the picker → next entry (moves, items, crew)
    int overridePick() const { return overridePick_; }
    int overrideMoveCount() const;                // picker rows that are moves
    const std::vector<OverrideItem>& overrideItems() const { return overrideItems_; }
    // The crew row this picker is offering (label == nullptr when there is none) and
    // whether it contributes a row at all: the render walks the same three bands.
    const CrewExploit& overrideCrew() const { return crewExploit_; }
    int overrideCrewRows() const { return crewExploit_.label ? 1 : 0; }
    // --- The metamorphic LOCK band -------------------------------------------
    // Rows for every wildcard slot that has already fired once. Committing one spends the
    // Exploit use to freeze that slot on the move it last rolled: the slot stops drawing
    // and becomes an ordinary one for the rest of the fight.
    //
    // Empty for every fighter not running Polymorph, and empty in a duel because the
    // picker never opens there at all (exploitUses is 0, core/model/pvp_battle.h).
    int overrideLockCount() const;
    // The player slot the i-th lock row refers to, or -1.
    int overrideLockSlot(int i) const;
    // The move that row would commit to (its slot's last roll), or nullptr.
    const MoveDef* overrideLockMove(int i) const;
    // --- The picker's two levels --------------------------------------------- Level
    // 1 lists the bands this fight has, at most four rows. LEVEL 2 is the rows inside
    // the chosen band, and the only level whose length is unbounded, which is why the
    // screen windows it.
    //
    // A picker with ONE band opens straight at level 2. leaveOverrideBand answers false
    // there, which is how the caller knows C means cancel rather than back.
    bool overrideAtBands() const { return overrideAtBands_; }
    int overrideBandCount() const;                    // bands holding at least one row
    OverrideBand overrideBandAt(int i) const;         // the i-th band that is present
    int overrideBandPick() const { return overrideBandPick_; }
    int overrideBandRows(OverrideBand b) const;       // rows that band contributes
    int overrideBandFirst(OverrideBand b) const;      // its first flat index
    OverrideBand overrideBandOf(int flatPick) const;  // the band a flat row sits in
    // B at level 1 → descend onto that band's rows. False when already at level 2, so
    // the caller falls through to commitOverride and B keeps one meaning per level.
    bool enterOverrideBand();
    // C at level 2 → back to the band list, landing on the band just left. False when
    // there is no level 1 to return to, so the caller cancels the picker instead.
    bool leaveOverrideBand();
    void commitOverride();      // B → force the chosen move / use the item / fire the crew
                                 // Exploit; spends one use either way
    void cancelOverride();      // C → close the picker, no spend
    // A committed item's id (set by commitOverride, applied Health-side already);
    // returns it once then clears, so the Game consumes the stack + out-of-combat
    // effect exactly once. nullptr when the last commit was a move (or none).
    const char* takeCommittedItem();

    // Flee / quit. Safe → immediate quit (Fled). Live → escape roll; a fail
    // gives the enemy a free turn. `seedFlee` keeps the roll deterministic.
    void flee();

    // --- Inspectors (render + tests) ---------------------------------------
    const Combatant& player() const { return player_; }
    const Combatant& enemy() const { return enemy_; }
    Outcome outcome() const { return outcome_; }
    // The player side did not win a fight it fought to the end: a Lose, or a Draw, which
    // every result path treats as one. False while Ongoing and on a flee.
    bool lostOrDrawn() const { return outcome_ == Outcome::Lose || outcome_ == Outcome::Draw; }
    // Execution-Override (Trojan passive): the % chance `trojan` hijacks an enemy move.
    // 0 for a non-Trojan side (checked before any rng() draw at the call site); else
    // kExecOverrideBasePct + the armed traps' bonuses. Public so it's directly assertable.
    int execOverrideChance(const Combatant& trojan) const;
    Stakes stakes() const { return stakes_; }
    bool playerActsFirst() const { return playerFirst_; }
    bool playerTurnNext() const { return playerTurn_; }
    const char* lastMoveName() const { return lastMoveName_; }
    int lastDamage() const { return lastDamage_; }
    bool lastByPlayer() const { return lastByPlayer_; }
    bool lastWasCharge() const { return lastWasCharge_; }
    // True when lastDamage() was HELD by the target's ransom pool instead of taken:
    // the hit landed in full, its riders applied, but no Health moved. The combat
    // screen captions the popup differently for it, so a still Health bar under a
    // damage number reads as the passive working rather than as a stuck gauge.
    bool lastRansomed() const { return lastRansomed_; }
    // Whether the last resolved turn was one fighter SWINGING AT THE OTHER: an attack that
    // reached its target, whether it landed or was absorbed. False for a defend, an item, a
    // crew Exploit, a wind-up, and the passive ticks. The combat screen's directional cues
    // read this rather than lastDamage(): a shielded swing deals 0 and is still an attack,
    // and a ransom bill deals plenty and is not one.
    bool lastWasStrike() const { return lastWasStrike_; }
    // The last resolved turn was a stunned fighter's skipped one (lockTurns).
    bool lastWasStunned() const { return lastWasStunned_; }

    // How many strikes this fight has resolved, either side. The combat screen walks its
    // strike mark's pair off this (ui/combat_screen.cpp) so no two swings in a row draw the
    // same frame. Derived from the resolved turn (setLast), never from a clock, so both
    // devices of a duel land on the same frame with nothing sent between them.
    int strikeCount() const { return strikeCount_; }
    // The Worm replica the last resolved turn destroyed, if any (see WormKill).
    const WormKill& lastWormKill() const { return lastWormKill_; }
    const Seizure& lastSeizure() const { return lastSeizure_; }
    // Consecutive same-actor turns; 0 before the first turn, and reset to 1 the instant the
    // other side acts. Drives the feeding-frenzy render pacing (Game::combatBeatsForTurn)
    // and the steal-attack combo bonus (applyEffect) off the SAME count, so a burst that
    // looks faster also hits harder.
    int streakCount() const { return streakCount_; }
    bool streakIsPlayer() const { return streakIsPlayer_; }
    // The enemy's active channel (UI_MOVE_CHANNEL cue), or nullptr if none.
    const MoveDef* enemyChannel() const;
    int enemyChannelLeft() const { return enemy_.channelLeft; }

private:
    Combatant& seat(Side s) { return s == Side::Player ? player_ : enemy_; }
    const Combatant& seat(Side s) const { return s == Side::Player ? player_ : enemy_; }
    uint32_t rng();
    int chooseMove(Combatant& self);                 // autonomous roll (lean + no-repeat)
    // The two pools chooseMove draws from. -1 = nothing qualifies: keep what you had.
    enum class SlotPool { AnyButLast, AnyAttack };
    int pickSlot(const Combatant& self, SlotPool pool);
    void resolveTurn(Combatant& actor, Combatant& target, Side side);
    // resolveTurn's phases. A `bool` return means the phase used up the turn.
    struct TurnCast {
        int moveIdx = -1;                    // the equipped slot this turn casts from
        const MoveDef* mv = nullptr;         // what actually resolves (a step, a wild roll)
        const MoveDef* chained = nullptr;    // the follow-up step, when this turn is one
        const WildPool* wild = nullptr;      // the wildcard pool `mv` was rolled from
    };
    bool payTurnStartDebts(Combatant& actor, Side side);
    void healAtTurnStart(Combatant& actor);
    bool settleRansom(Combatant& actor, Side side);
    bool spendStun(Combatant& actor, Side side);
    TurnCast pickCast(Combatant& actor, Side side);
    bool hijackCast(Combatant& actor, Combatant& target, const TurnCast& cast, Side side);
    bool windUpChannel(Combatant& actor, const TurnCast& cast, Side side);
    void absorbCast(Combatant& actor, const TurnCast& cast);
    void landCast(Combatant& actor, Combatant& target, const TurnCast& cast, Side side);
    void repeatOnFailover(Combatant& actor, Combatant& target, const TurnCast& cast,
                          Side side);
    // The single applier for every CrewExploitKind: a new crew ability is one enum
    // entry (content_crews.h) plus one case here. `self` is the side arming it, so the
    // human's commit and an AI firing its own run the identical code; `side` only
    // captions the popup.
    void armCrewExploit(Combatant& self, const CrewExploit& x, Side side);
    // The commit-path wrapper: arm the picker's crew row onto the player.
    void applyCrewExploit();
    // `actor` is about to take its turn, if it carries an unfired autoExploit whose
    // Health trigger has come, arm it and report true, which SPENDS the turn. False
    // (the common case) leaves the turn to a move.
    bool fireAutoExploit(Combatant& actor, Side side);
    // Offer `c` the turn that just resolved, so a turn-metered crew Exploit can burn one
    // off its clock; `actedThisTurn` says which side of the turn `c` was on, the two kinds
    // counting opposite clocks. Called for both fighters and always AFTER checkOutcome, so
    // the turn that needed a death-save pays out at the count it was armed with.
    void tickCrewExploitClock(Combatant& c, bool actedThisTurn);
    // `moveIdx` is the actor's slot index for `mv` (into actor.moves): needed by
    // Prowlware to rank that move's Attack power (attackPowerRank).
    void applyEffect(Combatant& actor, Combatant& target, const MoveDef* mv,
                     Side side, int moveIdx);
    // The pure rider rule, which the LOADOUT screen relies on.
    //
    //   A cast that deals no damage lands its effect on the enemy pet directly, whatever
    //   that pet is standing behind.
    //
    // Every defence in this file absorbs DAMAGE. A pool eats it, a brace spends itself on
    // it, a mirror deletes it, a worm replica stands in front of it, a Trojan trap springs
    // on it. None of them stops a turn spent entirely on an effect: the caster gives up
    // the whole turn for the whole effect, however well the target is defended.
    //
    // The rule needs no flag and no keyword: every interception in the pipeline is already
    // guarded on damage (`dmg > 0`, or `baseDmg > 0` for a trap), so a zero-damage cast
    // reaches the rider phase having met none of them. A new interceptor must keep a damage
    // guard, or it breaks this rule and the loadout screen shows wrong text.
    //
    // The corollary the same rule states from the other side: a status rider RIDES on
    // damage, so a defence that ate the damage ate the rider too (applyOnHitRiders). The pool
    // counters a high-economy move precisely because that move bought damage as well. What a
    // swing pays its OWN caster is not a rider on the target and needs no Health, only damage
    // dealt somewhere (payCaster), which is how a ramping kit eventually out-hits a bubble.
    //
    // --- The hit pipeline's phases, in running order ---------------------------------
    // applyEffect is a SEQUENCE, not a dispatch: one damage value carried through stages
    // that are each optional on their own. Each phase below names one stage. Only
    // mitigate() keeps locals, because its pierce/brace/floor negotiation IS those locals.
    //
    // The frenzy streak this actor is on, advanced or broken by the attack it just swung.
    void trackFrenzyStreak(Combatant& actor, const MoveDef& mv);
    // What the swing is worth before the target has any say: leans, mods, banked pools and
    // the fight's opening blow. Reads the actor only, which is what makes it phase one.
    int swingDamage(Combatant& actor, const MoveDef& mv, Side side, bool swingingSeized);
    // A worm replica intercepting the hit and eating it whole: a defender biting back at
    // `actor` as it does. True = the turn ended here.
    bool replicaAte(Combatant& actor, Combatant& target, const MoveDef& mv, int dmg,
                    Side side);
    // The wall: negate, pierce ladder, brace, the Defence curve and the min-1 floor.
    // `wallAbsorbed` comes back out because Defence T3 pays out of the wall's share alone.
    int mitigate(Combatant& actor, Combatant& target, const MoveDef& mv, int dmg,
                 int baseDmg, int& wallAbsorbed);
    // The three post-mitigation ceilings, in the order they compose: rank multiplier, hard
    // cap, deferred split.
    int capAndSplit(Combatant& actor, Combatant& target, int dmg, int moveIdx);
    // The Obfuscation pool taking the hit ahead of Health; only the overflow is returned.
    int soakShieldPool(Combatant& actor, Combatant& target, int dmg);
    // Deadman Switch: the parting blast a KO'd pet deals back. One shot per fight.
    void applyDeathBlast(Combatant& actor, Combatant& target);
    // What a landed hit pays its own caster: the two crew Exploits that read one.
    void applyCrewOnHit(Combatant& actor, int dmg);
    // The Lockout track's per-fight Power stack, capped per move and copied to a MITM holder.
    void stackLockoutPower(Combatant& actor, Combatant& mirror, const MoveDef& mv,
                           bool mitmCopy);
    // Stun, scramble and DoT: the riders a landed hit plants on the target. None reads the
    // damage, which is what lets them sit at the end rather than inside the chain.
    void applyOnHitRiders(Combatant& target, const MoveDef& mv);
    // The Defend branch, whole: brace or pool or worm body, the Cipher track, the seizure
    // it arms and the Trojan trap it stacks.
    void applyDefend(Combatant& actor, Combatant& mirror, const MoveDef& mv, bool mitmCopy,
                     int moveIdx, Side side);

    // The steal track's whole family, called by payCaster once a swing dealt damage to
    // anything. Each helper handles one effect family. The mitigation chain above the call
    // and the payout below it are separate, and only the chain needs the locals it
    // accumulates. `reachedHealth` gates only the current-Health drain; every other steal
    // is paid on damage dealt to anything (payCaster).
    void applyStealTrack(Combatant& actor, Combatant& target, const MoveDef& mv,
                         bool reachedHealth);
    // What a damaging swing pays its caster (steals, crew on-hit, the Lockout stack) on
    // damage dealt in any form, where a status rider needs Health.
    void payCaster(Combatant& actor, Combatant& target, Combatant& mirror, const MoveDef& mv,
                   bool mitmCopy, int dealt, bool reachedHealth);
    // A turn spent bracing turns the held ransom pool into Power (kRansomBracePowerPctByStage).
    void workUp(Combatant& actor);
    // A power siphon as a transfer (kStealPowerGainPct to the thief). True when any moved.
    bool siphonPower(Combatant& actor, Combatant& target, int pct);
    // The Trojan line's trap, spent on the hit that sprang it: `dmg` in, what still reaches
    // the target out, with the rebound measured against the pre-mitigation `baseDmg`.
    // Returns `dmg` unchanged when the target holds no trap.
    int springTrojanTrap(Combatant& actor, Combatant& target, int dmg, int baseDmg);
    // The Ransomware pair: the armed window banking a hit, and the full Cipher wall seizing
    // the move that landed it. Returns what was banked (0 when the window was shut), which
    // the caller owes back to Health; the hit itself still counts as landed.
    int bankRansomAndSeize(Combatant& target, const MoveDef& mv, int dmg);
    // What the TARGET deals back for having been hit: the wall's backscatter out of
    // `wallAbsorbed`, then the two thorns mods off the landed `dmg`. Called after the hit
    // is spent on Health, since Tripwire arms off what the hit left behind.
    void applyRetaliation(Combatant& actor, Combatant& target, int dmg, int wallAbsorbed);
    // Hand a seized move back and restore what it displaced (RansomSeizure). Called the
    // turn the ransom settles, and inert on a fighter holding nothing, so every path that
    // ends a ransom can call it without first asking whether there was a seizure.
    void releaseRansomSeizure(Combatant& c);
    // Ransom Note (Ransomware): whether `c`'s ransom window is armed for the turn it is
    // about to take. Rolled once per turn at turn-start, never per incoming hit.
    bool ransomArmRolls(const Combatant& c);
    // Perfect Bite (Phishing steal track): stage-scaled chance, rolled only while the
    // caster's Obfuscation shield is up, to double whichever of stealSpeedPct/
    // stealCurrentHpPct lands this hit (see applyEffect).
    bool bubbleBiteRolls(Stage stage);
    // Whether a stun rider beats `target`'s built-up lock resistance. Answers true with no
    // rng draw on an unresisted target, which is the common case.
    bool stunLands(const Combatant& target);
    // Shared Resources (Worm), the speed half: assign a worm side the OPPONENT's live
    // speed. Called from every scheduling point (begin + pickNextActor) rather than once
    // at fight start, so a mid-fight speed change on either side is matched immediately.
    // No rng, and no effect on a fight without exactly one Worm in it.
    void syncWormSpeed();
    // Shared Resources (Worm), the replication half: roll `mv`'s replicaSpawnPct for a
    // spawn into a free slot. The move's kind decides which sort spawns and both magnitudes
    // are read off `mv`. The caller checks replicaSpawnPct > 0 first, so no rng is drawn
    // for a line that doesn't replicate.
    void rollWormSpawn(Combatant& actor, const MoveDef* mv);
    // Advance the speed gauges and return whether the player takes the next action.
    // Reads live speed, so a mid-fight speed change (siphon, buff) shifts the tempo at
    // once. Deterministic (no rng), so replays stay reproducible.
    bool pickNextActor();
    void setLast(const char* name, int dmg, Side side, bool charge,
                 bool ransomed = false, bool strike = false);
    void checkOutcome();

    Combatant player_, enemy_;
    Stakes stakes_ = Stakes::Safe;
    Outcome outcome_ = Outcome::Ongoing;
    int turnsTaken_ = 0;        // actions resolved this fight: the kCombatTurnCap clock
    bool playerFirst_ = true;
    bool playerTurn_ = true;
    uint32_t rng_ = 1;
    float plGauge_ = 0;         // speed-accumulator scheduler (see pickNextActor):
    float enGauge_ = 0;         // each side's gauge, filled by its speed, spent per action
    // Speed T1's "first". There is one opening hit per fight, so the flag belongs to the
    // fight: a defender who takes the first blow must not keep its own first strike.
    bool firstHitLanded_ = false;
    int streakCount_ = 0;       // see streakCount() above
    bool streakIsPlayer_ = true;

    int overrideUsesLeft_ = 1;      // Exploit uses remaining this fight
    int overrideUsesTotal_ = 1;     // allowance at fight start (for the pip readout)
    bool overrideOpen_ = false;
    // The scramble's two halves, both rebuilt at every openOverride and neither persisted:
    // the row permutation (display -> real, band-local) and the cipher the labels are
    // drawn through. Rebuilt per OPEN rather than per turn so one visit to the picker is
    // a stable thing to reason about, and re-rolled on the next so it cannot be memorised.
    void buildOverrideOrder();
    int overrideDisplayRow(int realRow) const;
    const char* overrideRawLabel(int realRow) const;
    int firstLegibleIn(OverrideBand band) const;
    uint8_t overrideOrder_[kOverridePickerMaxRows] = {};
    CantCipher overrideCipher_;
    SigilSet overrideSigils_ = 0;
    bool overrideAtBands_ = false;              // cursor on the band list, not on rows
    int overrideBandPick_ = 0;                  // index into the PRESENT bands
    int overridePick_ = 0;          // index into [moves..., items...]
    int forcedMoveIdx_ = -1;        // committed override → the player's next move
    std::vector<OverrideItem> overrideItems_;   // combat-usable items this picker
    CrewExploit crewExploit_;                   // the crew row this picker offers (if any)
    const char* committedItemId_ = nullptr;     // set when an item is committed
    char itemPopup_[16] = "";                   // backing store for the PATCH / crew popup

    const char* lastMoveName_ = "";
    int lastDamage_ = 0;
    bool lastByPlayer_ = false;
    bool lastWasCharge_ = false;
    bool lastRansomed_ = false;
    bool lastWasStrike_ = false;
    bool lastWasStunned_ = false;
    int strikeCount_ = 0;
    WormKill lastWormKill_;
    Seizure lastSeizure_;
};

// Fill `c.chainFollow` from each equipped move's MoveDef::chainNextId, resolved against
// the chain-step table. Called by every Combatant builder (the player's pet, a PVE
// enemy and a duel/arena fighter), because a chain belongs to the move and so to
// whoever holds it. Idempotent; safe to call after `moves` is final.
void resolveChains(const ContentRegistry& reg, Combatant& c);

// Build the wildcard draw pools for every slot of `c` holding a metamorphic row, resolved
// against `stage` (see the definition). Sets Combatant::polymorphic when any slot does.
void buildWildPools(const ContentRegistry& reg, Combatant& c, Stage stage);

// Build the player Combatant from live game state (active pet + loadouts + mods).
Combatant makePlayerCombatant(const ContentRegistry& reg, const CreatureDef& pet,
                              const MoveLoadout& moves, const ModSlots& mods);

// Fold a pet's earned per-level stat points into an already-built Combatant, in the
// order power / defense / speed / maxHealth. Additive on top of the branch multipliers
// and mods, and it refills Health so the raised maximum starts full.
//
// A free function rather than part of makePlayerCombatant because two callers must
// produce byte-identical results from it: the Game building its own pet
// (game_combat.cpp) and makePvpCombatant rebuilding a REMOTE pet from its wire spec
// (core/model/pvp_battle.h). A duel's two devices resolve the same seeded fight only
// while both sides' stats agree exactly, so this arithmetic lives in exactly one place.
void applyLevelStatPoints(Combatant& c, const int statPoints[kLevelStatCount]);

// The level-Power % bonus for `points` earned Power points, and the max-Health % bonus (of
// the pet's body) for `points` earned max-Health points. Both ACCELERATE past their
// specialisation point (tunables.h), and neither caps.
int levelPowerPct(int points);
int levelHealthPct(int points);

// What a max-Health percentage is measured against: the fighter's stage body, or (on one
// not built from a pet) its whole max Health.
int healthBody(const Combatant& c);

// Defence's investment tiers, each a total function of the earned Defence points: what
// the stat buys past a rung besides more rating (tunables.h explains which and why).
//
// pierce resist: the % an attack's own armorPiercePct is cut by before it is applied. brace
// retain: what Defence investment ADDS to the baseline share of an unspent one-shot brace
// that carries to the next hit (kBraceRetainBasePct). 0 below the threshold, so an
// uncommitted pet keeps only the baseline.
int levelDefensePierceResistPct(int points);
int levelDefenseBraceRetainPct(int points);
int levelDefenseBackscatterPct(int points);

// Power's and max-Health's own tiers, the same shape: a total function of the earned
// points, 0 below the rung. (Their T1 is not here: it is the accelerating band, which
// levelPowerPct/levelHealthPct already carry.)
int levelPowerPiercePct(int points);
int levelPowerGuardSmashPct(int points);
int levelHealthScrubPct(int points);
int levelHealthOwnDamagePct(int points);

// Speed's three. T1 and T3 are totals like the rest; T2 is the exception: the underdog
// bonus needs an opponent, so it takes both sides' point counts and applySpeedRivalry is
// what calls it once both exist. It returns the EXTRA initiative, already clamped so the
// catch-up can reach parity and never pass it (a rung that let 16 points out-run 20
// would invert the stat it is attached to).
int levelSpeedFirstStrikeMult(int points);
int levelSpeedAdrenalinePerStep(int points);
int levelSpeedUnderdogBonus(int points, int enemyPoints);

// Speed T2, applied. Re-derives BOTH sides' initiative from their Speed points now that
// each can see the other, and is a no-op unless one of them has earned the rung and is
// behind. Called once per fight, at the point the two combatants first stand together
// (Combat::begin): a Combatant built alone cannot know whether it is slower.
void applySpeedRivalry(Combatant& a, Combatant& b);

// Speed T3, read live: this fighter's initiative INCLUDING what its missing Health is
// currently paying. Every scheduling decision goes through this rather than `speed`, so
// the bonus tracks damage as it lands; `speed` itself stays the fighter's own stat, which
// is what the siphons move and the combat screen diffs against baseSpeed.
float effectiveSpeed(const Combatant& c);

// The Defence stat's DEF rating, for `points` earned Defence points: linear and uncapped
// (kLevelDefensePerPoint). Shared with the DeepWeb dive's rolled enemies, held to the same
// curve the pet is.
int levelDefenseRating(int points);

// THE DEFENCE CURVE: what a hit of `dmg` is worth after a DEF rating of `defense`. At or
// above zero it lands at dmg * 100 / (100 + defense): every point is +1% effective Health
// and no rating reaches immunity, so nothing needs a cap. Below zero it lands at
// dmg * (2 - 100 / (100 - defense)), so shredded armour costs up to double and never more.
// Every site that puts damage through a fighter's Defence calls this, so the curve is one
// answer rather than one per mechanic.
int defendedDamage(int dmg, int defense);
// The same curve read as the share of a hit it removes, in whole percent: negative when
// the rating is (a hit lands heavier). For prose and panels, and for mechanics authored
// against "the wall's cut" (kRansomSeizedWallPct); the attack path uses defendedDamage.
int defenseCutPct(int defense);

// OVERFLOW: what a bonus the brace cap refused is worth instead, in max-Health. The one
// pool nothing caps. `body` is healthBody of the fighter being paid. A pet already at the brace cap earns nothing from the next Defence
// point or absorbed move otherwise, and no screen says so.
//
// Paid at the level table's rate: `perPointPct` is what one point bought of the clamped
// stat, converted into max-Health. One max-Health point's % of `body` per point refused.
// Nothing new to tune, and overflowing is never worth MORE than not overflowing. Pays a
// pet's EARNED bonuses only, never a spec-built enemy.
int capOverflowHealth(int overflowPct, int perPointPct, int body);
// Build an enemy Combatant from a spec.
Combatant makeEnemyCombatant(const ContentRegistry& reg, const CombatEnemy& spec);

// Sim-Battle practice dummies. A tougher tier = a better test + more
// growth, still zero risk. Tier count + stats are content/balance.
constexpr int kSimDummyTiers = 2;
const char* simDummyName(int tier);
CombatEnemy simDummy(int tier);

// Scales a dummy to the pet's current level (the DeepWeb "match the pet" trick at a gentler
// rate), so the Basic/Hardened tiers stay a fair practice target as the pet grows. Mutates
// `e`; stamps `level`/`hasLevel` so the combat screen shows a number instead of "???".
void applySimDummyLevelScale(CombatEnemy& e, int petLevel);

// How many variants each tier of the wild roster rolls among. Named because code that
// asks what a rung can field walks them all (subAreaMovePool), and a bare 2 there would
// be unexplained.
constexpr uint32_t kWildMalbeastVariants = 2;

// The fixed wild-malbeast roster: index = bit position in Game's
// malbeastSeen/malbeastDefeated masks, so rows are only appended. Ids are the slugged
// (lowercase, non-alnum -> '_') form of each CombatEnemy::name, matching the 'Pedia catalog
// (tools/gen_pedia_data.py). The masks are uint16 (save.h), which is the ceiling: a 17th
// wild needs the save format widened first.
constexpr int kWildMalbeastCount = 16;
static_assert(kWildMalbeastCount <= 16, "the seen/defeated masks are uint16");
extern const char* const kWildMalbeastIds[kWildMalbeastCount];  // "glitchhog" .. "vulnture"

// Roster row `rosterIdx` (clamped): for a walk over every wild, as opposed to the
// pairs an area or tier fields.
CombatEnemy wildMalbeastAt(int rosterIdx);

// The roster's deepest tier: an area deeper than it fields a tier-3 body.
constexpr int kWildTopTier = 3;

// A TIER's pair (1..kWildTopTier, deeper clamps), rolled among kWildMalbeastVariants.
// `variantRoll` is caller-owned (the shared Game LCG) so the pick is deterministic under a
// fixed seed; 0 picks the first variant. What the Deepweb Dive fields, and what a named
// pair falls back to when it names none.
CombatEnemy wildMalbeast(int sectorTier, uint32_t variantRoll = 0);

// An AREA's pair: the two wilds its row names (AreaDef::wilds), or its tier's pair when it
// names none. This is what a walk in ladder area `areaIdx` meets.
CombatEnemy wildMalbeastIn(int areaIdx, uint32_t variantRoll = 0);

// A named PAIR's wild: `pair` holds roster ids (AreaDef::wilds, or kDarkWebWilds for the
// crawl, which has no AreaDef), with `fallbackTier`'s pair standing in when it names none.
CombatEnemy wildMalbeastOf(const char* const (&pair)[kWildMalbeastVariants], int fallbackTier,
                           uint32_t variantRoll = 0);

// Resolve a CombatEnemy::name (e.g. "GlitchHog", "Segfault Pup") to its roster index
// by slugging (lowercase, non-alnum -> '_') and matching against kWildMalbeastIds.
// Returns -1 for anything not on the roster (sub-area/area bosses, Sim dummies, the debug
// "Lethal" enemy), so only the WILD malbeast path ever sets a seen/defeated bit.
int wildMalbeastIndex(const char* enemyName);

// Within-sub-area / between-area wild difficulty ramp. wildMalbeast() gives a sector's
// sub-0 baseline; this thickens it as the player pushes deeper, so early sub-areas stay
// winnable for a fresh pet while later ones gate on a stronger pet. `areaIdx` and `sub`
// fold into one depth rung. Stamps the rung's band centre as `level` (applyLevelBand moves
// it to the pet) and applies the stat half of a level-up, so deeper wilds are meaner.
//
// It is also the only per-AREA statement in an otherwise tier-keyed path: it reads the
// area's own wild pair off its row (AreaDef::wildAttackMoveId / wildDefendMoveId). The
// Attack at every rung, the Defend from kWildAreaDefendSub. wildMalbeast() is keyed by
// tier, and three tiers are shared across five areas, so this is where an area is itself.
void applyWildSubAreaRamp(CombatEnemy& e, int areaIdx, int sub);

// A wild body read back as stat points over the top tier's frame (kWildBodyFrame*), in
// spendStatBudget's order: power, defense, speed, Health. Exact for the rows authored on
// that frame (every area pair past tier 2, and the crawl's).
void wildBodyPoints(const CombatEnemy& e, int (&out)[kLevelStatCount]);

// How far one meeting at sub-area `sub` may move each stat's share of the body, in percent
// either way: kWildSpreadFirstPct at an area's first sub-area, kWildSpreadStepPct less
// at each one after, so the body homes in on its authored shape as the player goes deeper.
int wildBodySpreadPct(int sub);

// How much bigger every stat of a wild body is at sub-area `sub`, in percent: 0 at an
// area's first, kWildClimbLastPct at its last, in even steps (applyWildSubAreaRamp).
int wildBodyClimbPct(int sub);

// One meeting's body for a ladder wild, called after applyWildSubAreaRamp: each stat the
// body has is reweighted within wildBodySpreadPct(sub), then all are scaled back so the
// body is as big as before and only distributed differently. The endless zones skip it:
// their bodies are already a random spend on the pet's level. `roll` is caller-owned (the
// shared Game LCG).
void rollWildBody(CombatEnemy& e, int sub, uint32_t roll);

// A ladder band's centre at `rung` of area `areaIdx` (kBandLevelsPerArea). A wild sits on
// its sub-area's rung and a boss on the one past it, so `rung` may reach
// kSubAreasPerArea, or go negative for an escort drawn below the area's first sub-area.
int ladderBandCentre(int areaIdx, int rung);

// The effective level inside the band around `centre` for a pet at `petLevel`.
int bandedLevel(int centre, int petLevel);

// Moves `e` from its band centre (`e.level`) to its banded level for `petLevel`, and adds or
// removes one stat point per level moved: drawn from `roll`, or evenly across the four
// stats when `roll` is null so an authored boss is the same wall every time.
void applyLevelBand(CombatEnemy& e, int petLevel, const uint32_t* roll);

// Level-difference XP scaling: a wild win's flat base scaled by how the ENEMY's level
// compares to the PET's; kWildXpOverLevelPct% per level above it and the gentler
// kWildXpUnderLevelPct% per level below, clamped to [kWildXpDiffMinPct,
// kWildXpDiffMaxPct]. Rewards punching up more than it taxes farming a shallow sub-area,
// and never pays zero. Result is at least 1.
int wildWinXp(int baseXp, int enemyLevel, int petLevel);

// The level a wild in each endless zone fights at against a pet of `petLevel`, `depth` wins
// in: the pet's own, plus a logarithmic bonus. The scalers below stamp it on the enemy, and
// the walk's XP readout prices a win by it. The dive's bonus waits out kDeepWebRampFreeDepth.
int deepWebEnemyLevel(int petLevel, int depth);
int darkWebEnemyLevel(int petLevel, int depth);

// The DEEPWEB DIVE endless-zone scaler: takes an endgame (tier-3) wild `e` and scales it to
// the PET's level, stamping `e.level = petLevel + kDeepWebEnemyLevelOffset` (parity at
// depth 0, so wildWinXp pays full base XP). The stat points it then spends answer only the
// pet's SURPLUS over kEndlessParLevel, so the same body is a fair fight at the level the
// zone opens at and a peer past it. `depth` is the dive's win-streak, adding
// `floorLog2(depth+1) * kDeepWebDepthLevelPerLog2` effective levels (a fast early ramp
// that flattens, so a deep streak never runs away), plus a linear point term that does not.
// Both depth halves wait out kDeepWebRampFreeDepth. Mutates `e`; `petLevel`/`depth` clamp
// at 0. `roll` is caller-owned (the shared Game LCG).
void applyDeepWebScale(CombatEnemy& e, int petLevel, int depth = 0, uint32_t roll = 0);

// The DARKWEB CRAWL's scaler. The terminal zone's half of what applyDeepWebScale does
// for the dive, on its own constants (darkweb_crawl/area.h): no foothold, twice the linear
// depth term, and the deep pool for a kit. Kept as its own function rather than a flag on
// the dive's because the two zones are tuned against different players, and one function
// reading two constant sets by a bool is how they drift into each other.
void applyDarkWebScale(CombatEnemy& e, int petLevel, int depth = 0, uint32_t roll = 0);

// What a DIVE enemy knows at `depth`: two distinct ids drawn from that depth's rung
// (deepweb_dive/area.h documents the rungs and the boss-move gate). Split out from
// applyDeepWebScale so the depth→kit rule can be tested without building an enemy.
std::vector<const char*> deepWebMoveIds(int depth, uint32_t roll);

// The depth ramp's Bits half. normalBitsReward is keyed to diffPips/stage-rank and cannot
// see the level bonus applyDeepWebScale grants XP through, so a deep dive would otherwise
// pay flat Bits forever. Mirrors the same logarithmic curve onto Bits: returns a percentage
// (100 = unchanged) the caller multiplies the rolled Bits by, clamped to
// kDeepWebDepthBitsMaxPct. `depth` clamps at 0.
int deepWebDepthBitsPct(int depth);

// The CRAWL's half of the same job, on its own constants (darkweb_crawl/area.h): the same
// curve shape, steeper per rung and with a higher ceiling. Its own entry point, like
// applyDarkWebScale, because the two zones are tuned for different players. `depth` clamps
// at 0.
int darkWebDepthBitsPct(int depth);

// A boss run. `rounds` is the ordered gauntlet: a single boss is a gauntlet of length 1;
// a multi-boss run fights them back-to-back with Health carried across. `stageRank` is the
// opponent's stage-rank R used by the Bits payout (Process 2, Script 3, Daemon 4); `name`
// banners the confrontation.
struct BossGauntlet {
    const char* name;
    int stageRank;
    std::vector<CombatEnemy> rounds;
};

// A SUB-AREA boss: a strong malbeast, unlocked by a 10-win streak and fought manually.
// `area` picks the roster + tier; `sub` scales the Health/speed climb (sub 4 = the
// signature apex). Usually one round, but a row may author escorts (SubBossDef::rounds)
// which run back-to-back on the area boss's carried-Health plumbing, so a caller never has
// to know which shape it got.
BossGauntlet subAreaBoss(int area, int sub);

// The AREA boss: a gauntlet of the area's five sub-area bosses fought back-to-back with
// carried Health. Unlocked once all five sub-areas are cleared; beating it clears the area
// and grants the Title. Always exactly kSubAreasPerArea rounds: each sub-area's boss
// itself, without the escorts from its own fight.
BossGauntlet areaBoss(int area);

// The area's GUARDIAN, as a single enemy. Met on the WALK rather than the ladder. An
// EXPL Wi-Fi event whose sighting queue came up empty is what summons it
// (game_shiboleet.cpp), so it is one enemy and not a gauntlet, and there is no clear
// flag it can set.
//
// Drawn on the same depth spine every boss is, at the rung `sub` the pet is standing on,
// then stepped up by the shared kGuardian* margin (tunables.h): always a step above the
// stretch it was met in, never a fixed wall at the area's deepest. It deliberately does
// NOT carry that area's apexThreatMoveId, so the signature boss stays the only way to
// earn it.
CombatEnemy guardianEnemy(int area, int sub);

// What a ZONE can teach: every move id carried by anything that can be fought in it,
// deduplicated. A win teaches out of the beaten enemy's own kit
// (Game::rollEnemyMoveDrop), so this is that same question asked of a place instead of a
// fight: the union of the wild roster at that rung, the boss(es) standing there, and the
// area's guardian, which is met on the walk and so belongs to every stretch of it.
//
// Content only: it says nothing about any pet. Which of these a given pet could still
// LEARN is Game's filter (moveIsTeachable) applied over the returned list, and keeping
// the two apart is what lets the pools be built once and the answer change per pet.
//
// Each returns a reference to a list built on first use and kept: the ladder's kits are
// fixed data, so re-deriving them per repaint would be the same answer rebuilt at 4fps.
const std::vector<const char*>& subAreaMovePool(int area, int sub);
// The AREA GAUNTLET's own pool: the five sub-area bosses at their own rungs plus the
// area boss's move, which rides the last round and nowhere else (areaBoss).
const std::vector<const char*>& areaGauntletMovePool(int area);
// The whole area: every sub-area's pool and the gauntlet's, as one list.
const std::vector<const char*>& areaMovePool(int area);
// The two endless zones. The dive's pool spans every depth rung plus the deep pool past
// kDeepWebBossMoveDepth; the crawl fights at that deep pool from its first step, so it
// carries the smaller list and not a copy of the dive's.
const std::vector<const char*>& deepWebMovePool();
const std::vector<const char*>& darkWebMovePool();

// Combat Bits payout, keyed to the opponent's stage-rank R. A NORMAL opponent pays a random
// integer in [R, R²]; a BOSS rolls that range R times and sums, a gauntlet accruing one
// roll per round and paying the lump at the end. `rng` is caller-owned and advanced in place.
int normalBitsReward(int stageRank, uint32_t& rng);
int bossBitsReward(int stageRank, uint32_t& rng);

} // namespace mal
