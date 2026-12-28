// combatant.h: one side of a fight: its stats, its kit and everything a fight does to it.
// Plain state plus the readings that need no opponent and no roll. The turns that move it
// are Combat's (combat.h).
#pragma once

#include <cstdint>
#include <vector>

#include "core/content/content_crews.h"     // CrewExploitKind: the crew Exploit vocabulary
#include "core/content/content_passives.h"  // the caps that size the per-fight arrays
#include "core/content/defs.h"
#include "core/model/mod_state.h"           // ModStateSet: the equipped mods' per-fight state
#include "core/model/wild_pool.h"
#include "core/model/worm_replicas.h"

namespace mal {

class ContentRegistry;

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
    void spendTurn(CrewExploitKind k) {
        if (ticking(k)) --turns;
    }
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
// (Combat::openPicker). The player's comes from their crew (content_crews.h); an AI's is
// rolled by whatever built the fighter. label == nullptr means "no Exploit".
struct CrewExploit {
    const char* label = nullptr;
    CrewExploitKind kind = CrewExploitKind::None;
    int magnitude = 0;
};
// A crew's signature Exploit, or none for no crew.
inline CrewExploit crewExploit(const CrewDef* c) {
    if (!c || c->exploit.kind == CrewExploitKind::None) return {};
    return {c->exploit.name, c->exploit.kind, c->exploit.magnitude};
}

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
    bool armed = false;                   // the Cipher stack is full; the next attack is taken
    int slot = -1;                        // which of the pet's own slots is occupied
    const MoveDef* heldMove = nullptr;    // ...and what is waiting to come back to it
    const MoveDef* heldFollow = nullptr;
    bool holding() const { return heldMove != nullptr; }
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
    // human at the picker (Combat::commitPick) or by this side firing its own (autoExploit):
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
    void raiseShield(int by) {
        shieldHp += by;
        if (shieldHp > phishShieldPeak) phishShieldPeak = shieldHp;
    }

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
    // cannot pick (ExploitPicker::legible). The fight itself is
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

    // Health won back in the fight, never past the ceiling.
    void heal(int hp) {
        health += hp;
        if (health > maxHealth) health = maxHealth;
    }
};

// Prowlware's multiplier for `moves[moveIdx]`: the rank of that move's Attack power among
// the DISTINCT Attack powers in `moves`, ascending, ties sharing a rank. 0 for a Defend
// move or an out-of-range slot, so a kit with one attack tier pays nothing; the mod
// rewards a power spread.
int attackPowerRank(const std::vector<const MoveDef*>& moves, int moveIdx);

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

// The GRUDGE, 0..kLedgerGrudgeMaxPct: how much Extortion Ledger's power bonus is scaled by
// what this pet holds unsettled, as a percentage of that bonus. Measured against the stage
// body, so it says how DEEP the pool is rather than how levelled the pet is.
int ledgerGrudgePct(const Combatant& c);

// How much of its Health a fighter has left, 0..100. Only a fighter that is down reads 0.
int healthPct(const Combatant& c);

// What a max-Health percentage is measured against: the fighter's stage body, or (on one
// not built from a pet) its whole max Health.
int healthBody(const Combatant& c);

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

} // namespace mal
