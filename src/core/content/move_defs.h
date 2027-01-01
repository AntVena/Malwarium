// move_defs.h: a combat move, and which pet may use it.
#pragma once

#include <cstdint>
#include <cstring>

#include "core/content/creature_defs.h"  // Stage, MoveKind

namespace mal {

// The fight rolls among a pet's equipped moves; the player picks which are equipped. Everything a
// move does to a fight is wiped when the fight ends.
struct MoveDef {
    using Kind = MoveKind;

    const char* id;          // stable id, e.g. "packet_storm"
    const char* displayName; // e.g. "Packet Storm"
    Kind kind;               // attack or defend: drives the loadout lean
    int power;               // attack: damage dealt · defend: damage mitigated
    int channelTurns;        // 1 = single-turn; >1 = multi-turn wind-up
    const char* effect;      // concrete effect text for the picker (not a hint);
                             // a template over this row's own fields: {power},
                             // {pierce}, {evade}, {dot}, ... (effect_text.h)
    // The stage a pet can equip it from. It may be OWNED earlier.
    Stage minStage = Stage::BootSector;

    const char* line = nullptr;   // nullptr = generic; else exclusive line id
    int stackPowerPct = 0;        // Lockout track: +% to the CASTER's Power on landing
    int stackPowerCap = 0;        //   this hit, accumulating up to this total (0 = off)
    int hardenCap = 0;            // Cipher track: what is left of this brace at the caster's
                                  //   next turn becomes DEF, up to this total (0 = off)
    int hardenOnHit = 0;          // or an attack: this much DEF on landing, scaled by Power, up to
                                  //   the same total
    int armorPiercePct = 0;       // this hit ignores this % of the target's guard +
                                  //   DEF rating (MBR Wipe: the wall doesn't matter)

    // --- Riders: each lands with any hit, whatever the damage ---------------------
    // Countered by the Watchdog Timer (the lock) and the Faraday Cage (the DoT).
    int lockTurns = 0;            // STUN: on a landed hit, freeze the target's next N turns
    int dotDamage = 0;            // DoT: on a landed hit, apply this much damage per turn...
    int dotTurns = 0;             //   ...for this many of the target's upcoming turn-starts

    // --- Steals ------------------------------------------------------------------
    // On a hit that deals damage, take this % of the target's current stat for the rest of the
    // fight. A move may set several, and all of them land.
    int stealPowerPct = 0;       // target's powerMultPct (floored, kStealPowerFloorPct)
    int stealDefensePct = 0;     // target's DEF rating (only a positive one gives)
    int stealMaxHpPct = 0;       // target's maxHealth ceiling, permanently for the
                                  // fight: the pool MOVES, so the caster gains the
                                  // ceiling AND the Health in it, and the target's
                                  // current Health clamps down to its new ceiling
    bool reels = false;          // a Phishing lure: its thefts are multiplied by the caster's
                                  // Trust (kPhishTrustMax)
    int trustGain = 0;           // Trust it adds on landing, past the one every lure does; with the bubble down, it brings the
                                  // next one that many turns sooner

    bool doublesCon = false;     // the next handover is twice as big, if the bubble lasts to see it

    // --- The bubble (Phishing, content_passives.h) -------------------------------
    // Each of its Defends does something to the bubble now, and to every later one.
    int bubbleMendPct = 0;     // % of a new bubble, added to the one that is up
    int bubbleThickPct = 0;    // every new one is this % thicker
    int bubbleSooner = 0;      // every new one is back this many turns sooner, and the next break
                               //   costs one Trust and not all of it
    int bubbleDot = 0;         // rot on whoever hits it, from now on
    int bubbleDotTurns = 0;

    // --- Traps (Trojan) ----------------------------------------------------------
    // 1 on a Defend that arms a trap (up to kTrojanTrapCap) instead of bracing. The next hit springs
    // one and spends it.
    int trapArm = 0;
    int trapMarks = 1;        // what one sprung is worth toward the Backdoor
    int trapReflectPct = 0;   // % of the hit thrown back, on top of all the wearer's defences stopped
    // DEF an attack takes off its target for the fight, before it lands. Scaled by Power, and it goes
    // below zero. On a trap, off whoever springs it.
    int stripDefense = 0;
    int stripPerMark = 0;     // and this much more for each Backdoor mark its caster has
    // An attack that leaves something waiting: at the end of the first turn the rival takes without
    // hitting, its rot lands again and it is a mark. One waits at a time.
    bool sleeps = false;

    // --- Worm replication track (Worm line) --------------------------------------
    // 1 on a row that leaves a copy in one of the caster's free slots (kWormReplicaSlots): an Attack
    // leaves an attacker on the rival, a Defend a defender at home. Each is worth a share of the
    // parent: an attacker's damage of this move's power, a defender's Health of its maxHealth.
    int replicaSpawn = 0;
    int replicaPowerPct = 0;
    int replicaHealthPct = 0;
    int replicaClogPct = 0;      // what its attacker slows the rival by, over kWormClogPct
    // What the rows do with a swarm already there, attackers and defenders alike.
    int powerPerCopy = 0;
    int dotPerCopy = 0;
    int copyMendPct = 0;         // of each copy's own max Health
    bool copiesGuard = false;    // every attacker comes home and is a defender of this row's

    // --- Chained moves -----------------------------------------------------------
    // The step the caster's next turn is spent on (Combat::resolveTurn), out of a table of its
    // own (content_chain_steps.cpp). Unlike a wind-up, both turns are real casts. Resolved
    // when the Combatant is built, so a fight never needs the registry.
    const char* chainNextId = nullptr;

    // --- Tempo refund ----------------------------------------------
    // How much sooner the next action comes, as a % of a full wait (kSpeedActionThreshold). A
    // brace costs the turn it does not swing, and no size of brace was worth that. The small
    // ones hand back most of it; one that also pools, traps, spawns or stacks gets none.
    int speedRefundPct = 0;

    int guardOnHit = 0;           // an attack that leaves its caster this much brace

    // --- Metamorphic wildcard rows ------------------------------------------------
    // A row that casts a random move in place of itself: a generic one of its own `kind`, or
    // one of these two lines'. Both null = an ordinary move. The pool is built with the
    // Combatant (buildWildPools).
    const char* drawLineA = nullptr;
    const char* drawLineB = nullptr;

    // --- Severance (The Silk Lode) -----------------------------------------------
    // For this many of the target's turns its A+C Exploit picker is shuffled and spelled in
    // the Cant, so a row the pet cannot read cannot be picked (ExploitPicker::legible). It
    // costs the player's hand and not the pet's turn. ModEffect::ScrambleWard answers it.
    int scrambleTurns = 0;

    // --- The held ransom (Ransomware) ---------------------------------------------
    // Whether casting this holds the next hit outright, where Ransom Note would roll for it.
    // Nothing without the passive.
    bool armsRansom = false;
    int ransomRaisePct = 0;      // a ransom already held grows by this much of itself
    bool stretchesRansom = false;   // one more turn on the ransom held, or on the next

    // Collects a held ransom early, for this % of it (Combat::collectRansom). Spends the pool, so
    // the caster gives up the turns it would have hardened in.
    int ransomCashPct = 0;

    // --- The arena's --------------------------------------------------------------
    // Before the hit: one armed trap, one worm copy, and this % of the target's bubble and stacked
    // Cipher wall are gone. What a line has BUILT, which a malbeast never has.
    int tearDownPct = 0;
    // Casts whatever the target last cast, in place of itself. Its own power is what it swings
    // when there is nothing to repeat (Combat::replayOf).
    bool replays = false;

    // --- Saying what a move does --------------------------------------------------
    // A content row names each thing its move does and leaves out the rest:
    //     attackMove("unwrite", "Unwrite", 15, Stage::Script, "...").pierces(40).rots(7, 4)
    constexpr MoveDef& forLine(const char* id) { line = id; return *this; }
    constexpr MoveDef& windsUp(int turns) { channelTurns = turns; return *this; }
    constexpr MoveDef& pierces(int pct) { armorPiercePct = pct; return *this; }
    constexpr MoveDef& locks(int turns) { lockTurns = turns; return *this; }
    constexpr MoveDef& scrambles(int turns) { scrambleTurns = turns; return *this; }
    constexpr MoveDef& rots(int damage, int turns) {
        dotDamage = damage;
        dotTurns = turns;
        return *this;
    }
    constexpr MoveDef& stealsPower(int pct) { stealPowerPct = pct; return *this; }
    constexpr MoveDef& stealsDefense(int pct) { stealDefensePct = pct; return *this; }
    constexpr MoveDef& stealsMaxHealth(int pct) { stealMaxHpPct = pct; return *this; }
    constexpr MoveDef& reelsIn() { reels = true; return *this; }
    constexpr MoveDef& doublesTheCon() { doublesCon = true; return *this; }
    constexpr MoveDef& gainsTrust(int by) { trustGain = by; return *this; }
    constexpr MoveDef& stacksPower(int pct, int cap) {
        stackPowerPct = pct;
        stackPowerCap = cap;
        return *this;
    }
    constexpr MoveDef& hardensTo(int cap) { hardenCap = cap; return *this; }
    constexpr MoveDef& hardensBy(int def, int cap) {
        hardenOnHit = def;
        hardenCap = cap;
        return *this;
    }
    constexpr MoveDef& refunds(int pct) { speedRefundPct = pct; return *this; }
    constexpr MoveDef& chainsTo(const char* stepId) { chainNextId = stepId; return *this; }
    constexpr MoveDef& mendsBubble(int mendPct, int thickerPct) {
        bubbleMendPct = mendPct;
        bubbleThickPct = thickerPct;
        return *this;
    }
    constexpr MoveDef& coversTheCon(int turnsSooner) { bubbleSooner = turnsSooner; return *this; }
    constexpr MoveDef& poisonsBubble(int damage, int turns) {
        bubbleDot = damage;
        bubbleDotTurns = turns;
        return *this;
    }
    constexpr MoveDef& armsTrap(int reflectPct) {
        trapArm = 1;
        trapReflectPct = reflectPct;
        return *this;
    }
    constexpr MoveDef& strips(int defense, int perMark = 0) {
        stripDefense = defense;
        stripPerMark = perMark;
        return *this;
    }
    constexpr MoveDef& marks(int count) { trapMarks = count; return *this; }
    constexpr MoveDef& waitsForAQuietTurn() { sleeps = true; return *this; }
    constexpr MoveDef& spawnsAttacker(int powerPct) {
        replicaSpawn = 1;
        replicaPowerPct = powerPct;
        return *this;
    }
    constexpr MoveDef& clogs(int pct) { replicaClogPct = pct; return *this; }
    constexpr MoveDef& hitsPerCopy(int power) { powerPerCopy = power; return *this; }
    constexpr MoveDef& rotsPerCopy(int damage) { dotPerCopy = damage; return *this; }
    constexpr MoveDef& mendsCopies(int pct) { copyMendPct = pct; return *this; }
    constexpr MoveDef& callsCopiesHome() { copiesGuard = true; return *this; }
    // The brace is what is left when there is no room.
    constexpr MoveDef& spawnsDefender(int healthPct) {
        replicaSpawn = 1;
        replicaHealthPct = healthPct;
        return *this;
    }
    constexpr MoveDef& armsTheRansom() { armsRansom = true; return *this; }
    constexpr MoveDef& raisesRansom(int pct) { ransomRaisePct = pct; return *this; }
    constexpr MoveDef& holdsRansomLonger() { stretchesRansom = true; return *this; }
    constexpr MoveDef& tearsDown(int pct) { tearDownPct = pct; return *this; }
    constexpr MoveDef& replaysLast() { replays = true; return *this; }
    constexpr MoveDef& collectsRansom(int pct) { ransomCashPct = pct; return *this; }
    constexpr MoveDef& drawsFrom(const char* lineA, const char* lineB) {
        drawLineA = lineA;
        drawLineB = lineB;
        return *this;
    }
};

constexpr MoveDef attackMove(const char* id, const char* displayName, int power, Stage minStage,
                             const char* effect) {
    return {id, displayName, MoveKind::Attack, power, /*channelTurns=*/1, effect, minStage};
}
constexpr MoveDef braceMove(const char* id, const char* displayName, int power, Stage minStage,
                            const char* effect) {
    return {id, displayName, MoveKind::Defend, power, /*channelTurns=*/1, effect, minStage};
}

// Whether `m` rolls its cast out of a pool instead of being one (MoveDef::drawLineA).
inline bool moveIsWildcard(const MoveDef& m) { return m.drawLineA || m.drawLineB; }

// Whether `m` works on a Phishing bubble instead of bracing.
inline bool moveWorksOnBubble(const MoveDef& m) {
    return m.bubbleMendPct > 0 || m.bubbleSooner > 0 || m.bubbleDot > 0;
}

// Whether landing `m` works a con: a Phishing attack, which hooks the rival and then raises Trust.
inline bool moveIsLure(const MoveDef& m) { return m.reels || m.trustGain > 0 || m.doublesCon; }

// Whether `m` does something with the copies already standing.
inline bool moveWorksTheSwarm(const MoveDef& m) {
    return m.powerPerCopy > 0 || m.dotPerCopy > 0 || m.copyMendPct > 0 || m.copiesGuard;
}

// Whether `m` fights by anything but strength: it takes a turn, a stat or a plan off the rival, or
// leaves something on the board to do its work. Hitting, bracing, growing and piercing are honest.
// It is what a ransom holds (Combat::holdATrick).
inline bool moveIsTrick(const MoveDef& m) {
    return m.lockTurns > 0 || m.dotDamage > 0 || m.scrambleTurns > 0 || m.stealPowerPct > 0 ||
           m.stealDefensePct > 0 || m.stealMaxHpPct > 0 || m.stripDefense > 0 ||
           m.tearDownPct > 0 || m.trapArm > 0 || m.replicaSpawn > 0 || moveIsLure(m) ||
           moveWorksOnBubble(m) || m.replays || moveIsWildcard(m);
}

// An attack that deals no damage, so no defence has anything to absorb (combat.h).
inline bool moveIsPureRider(const MoveDef& m) {
    return m.kind == MoveKind::Attack && m.power == 0 && !moveIsWildcard(m) &&
           (m.lockTurns > 0 || m.dotDamage > 0);
}

inline const char* moveKindTag(MoveDef::Kind k) {
    return k == MoveDef::Kind::Attack ? "ATK" : "DEF";
}

// What a GENERIC move mainly does, for the glyph it borrows when it has none of its own
// (ICON_MOVE_FAMILY_*). The first a row has wins: one that stuns and ticks is a stun.
enum class MoveFamily : uint8_t { Strike, Guard, Stun, Dot, Drain };
inline MoveFamily moveFamily(const MoveDef& m) {
    if (m.lockTurns > 0) return MoveFamily::Stun;
    if (m.dotDamage > 0) return MoveFamily::Dot;
    if (m.stealPowerPct || m.stealDefensePct || m.stealMaxHpPct)
        return MoveFamily::Drain;
    return m.kind == MoveDef::Kind::Attack ? MoveFamily::Strike : MoveFamily::Guard;
}

// Whether a pet of `petLine` (null for none) may learn or equip `m`. EVERY learn, drop and equip
// asks here.
inline bool moveAllowedForLine(const MoveDef& m, const char* petLine) {
    if (m.line == nullptr) return true;                       // generic: anyone
    return petLine != nullptr && std::strcmp(m.line, petLine) == 0;
}

// Owning a move is not enough: a locked one is neither equipped nor fielded.
inline bool moveUnlockedAtStage(const MoveDef& m, Stage petStage) {
    return stageIndex(petStage) >= stageIndex(m.minStage);
}

}  // namespace mal
