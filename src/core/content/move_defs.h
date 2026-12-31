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
    int stackDefensePct = 0;      // Cipher track: +DEF rating to the CASTER
    int stackDefenseCap = 0;      //   on casting this brace, up to this total (0 = off)
    int armorPiercePct = 0;       // this hit ignores this % of the target's guard +
                                  //   DEF rating (MBR Wipe: the wall doesn't matter)

    // --- Riders: each lands with any hit, whatever the damage ---------------------
    // Countered by the Watchdog Timer (the lock) and the Faraday Cage (the DoT).
    int lockTurns = 0;            // STUN: on a landed hit, freeze the target's next N turns
    int dotDamage = 0;            // DoT: on a landed hit, apply this much damage per turn...
    int dotTurns = 0;             //   ...for this many of the target's upcoming turn-starts

    // --- Steals ------------------------------------------------------------------
    // On a hit that deals damage, take this % of the target's current stat for the rest of the
    // fight. A move may set several, and all of them land. Speed and current Health also need
    // the caster's pool up (shieldHp > 0), and may be doubled by Perfect Bite
    // (content_passives.h).
    int stealPowerPct = 0;       // target's powerMultPct (floored, kStealPowerFloorPct)
    int stealDefensePct = 0;     // target's DEF rating (only a positive one gives)
    int stealSpeedPct = 0;       // target's CURRENT speed (floored, kStealSpeedFloor);
                                  // bubble-gated (see above)
    int stealCurrentHpPct = 0;   // target's CURRENT health, a lifesteal-style drain;
                                  // bubble-gated (see above)
    int stealMaxHpPct = 0;       // target's maxHealth ceiling, permanently for the
                                  // fight: the pool MOVES, so the caster gains the
                                  // ceiling AND the Health in it, and the target's
                                  // current Health clamps down to its new ceiling

    // --- Obfuscation pool (Phishing) ---------------------------------------------
    // 1 on a Defend that ADDS its brace to a second health bar (shieldHp) instead: it stacks on
    // recast, and damage reaches Health only once the pool pops.
    int shieldPool = 0;

    // --- Traps (Trojan) ----------------------------------------------------------
    // 1 on a Defend that arms a trap (up to kTrojanTrapCap) instead of bracing. The next incoming
    // attack triggers one and spends it. While armed, each also raises the odds of the
    // Execution-Override hijack.
    int trapArm = 0;
    int trapEvasionPct = 0;       // % of the triggering hit's final damage deleted
    int trapReboundPct = 0;       // % of the mitigated damage reflected at the attacker
    int trapArmorRot = 0;         // flat DEF stripped from the attacker (permanent)
    int trapPassiveBonusPct = 0;  // this armed trap's bump to the Execution-Override chance

    // --- Worm replication track (Worm line) --------------------------------------
    // The chance a cast leaves a copy in one of the caster's free slots
    // (kWormReplicaSlots): an Attack leaves an attacker, a Defend a defender. Each is worth a
    // share of the parent: an attacker's damage of this move's power, a defender's Health of
    // the parent's maxHealth. The passive multiplies both (content_passives.h).
    int replicaSpawnPct = 0;
    int replicaPowerPct = 0;
    int replicaHealthPct = 0;

    // --- Chained moves -----------------------------------------------------------
    // The step the caster's next turn is spent on (Combat::resolveTurn), out of a table of its
    // own (content_chain_steps.cpp). Unlike a wind-up, both turns are real casts. Resolved
    // when the Combatant is built, so a fight never needs the registry.
    const char* chainNextId = nullptr;

    // --- Tempo refund (Defend rows) ----------------------------------------------
    // How much sooner the next action comes, as a % of a full wait (kSpeedActionThreshold). A
    // brace costs the turn it does not swing, and no size of brace was worth that. The small
    // ones hand back most of it; one that also pools, traps, spawns or stacks gets none.
    int speedRefundPct = 0;

    // --- Poisoned data (Obfuscation pool rows) -----------------------------------
    // The DoT planted on whoever strikes the live pool. On the pool and not on an attack, so
    // a pet with one attack slot still deals damage by defending.
    int poolRetaliateDot = 0;
    int poolRetaliateTurns = 0;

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

    // The % of the held pool this deals the opponent: on top of an Attack's power, or as a
    // Defend goes up. Read, never spent, so the bill still lands whole.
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
    struct Trap { int evasionPct, reboundPct, armorRot, overridePct; };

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
    constexpr MoveDef& stealsSpeed(int pct) { stealSpeedPct = pct; return *this; }
    constexpr MoveDef& stealsHealth(int pct) { stealCurrentHpPct = pct; return *this; }
    constexpr MoveDef& stealsMaxHealth(int pct) { stealMaxHpPct = pct; return *this; }
    constexpr MoveDef& stacksPower(int pct, int cap) {
        stackPowerPct = pct;
        stackPowerCap = cap;
        return *this;
    }
    constexpr MoveDef& stacksDefense(int def, int cap) {
        stackDefensePct = def;
        stackDefenseCap = cap;
        return *this;
    }
    constexpr MoveDef& refunds(int pct) { speedRefundPct = pct; return *this; }
    constexpr MoveDef& chainsTo(const char* stepId) { chainNextId = stepId; return *this; }
    constexpr MoveDef& pools(int poisonDot = 0, int poisonTurns = 0) {
        shieldPool = 1;
        poolRetaliateDot = poisonDot;
        poolRetaliateTurns = poisonTurns;
        return *this;
    }
    constexpr MoveDef& armsTrap(Trap t) {
        trapArm = 1;
        trapEvasionPct = t.evasionPct;
        trapReboundPct = t.reboundPct;
        trapArmorRot = t.armorRot;
        trapPassiveBonusPct = t.overridePct;
        return *this;
    }
    constexpr MoveDef& spawnsAttacker(int chancePct, int powerPct) {
        replicaSpawnPct = chancePct;
        replicaPowerPct = powerPct;
        return *this;
    }
    // Certain, because the copy is the move; the brace is what is left when there is no room.
    constexpr MoveDef& spawnsDefender(int healthPct) {
        replicaSpawnPct = 100;
        replicaHealthPct = healthPct;
        return *this;
    }
    constexpr MoveDef& armsTheRansom() { armsRansom = true; return *this; }
    constexpr MoveDef& tearsDown(int pct) { tearDownPct = pct; return *this; }
    constexpr MoveDef& replaysLast() { replays = true; return *this; }
    constexpr MoveDef& cashesRansom(int pct) { ransomCashPct = pct; return *this; }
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
    if (m.stealPowerPct || m.stealDefensePct || m.stealSpeedPct || m.stealCurrentHpPct ||
        m.stealMaxHpPct)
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
