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

// An ARMED crew Exploit. One at a time; re-arming the same kind adds to its counter.
struct CrewExploitState {
    CrewExploitKind kind = CrewExploitKind::None;
    int charges = 0;    // charge-metered kinds (NegateNextHits, PowerByDamageDealt)
    int turns = 0;      // duration-metered kinds (DeathSaveRally)
    // Metered by charge, by turn, or STICKY: being the armed kind is the whole condition.
    bool armed(CrewExploitKind k) const { return kind == k && charges > 0; }
    bool ticking(CrewExploitKind k) const { return kind == k && turns > 0; }
    bool holds(CrewExploitKind k) const { return kind == k; }
    void spendTurn(CrewExploitKind k) {
        if (ticking(k)) --turns;
    }
    // A spent Exploit stops showing, with `kind` left set.
    bool live() const {
        return kind != CrewExploitKind::None &&
               (charges > 0 || turns > 0 || crewExploitIsSticky(kind));
    }
    // The number beside the tag: whichever counter this kind meters out of, and 0 for a
    // sticky kind, which crewExploitLabel then renders without an "xN".
    int count() const { return charges > 0 ? charges : (turns > 0 ? turns : 0); }
};

// An Exploit as OFFERED to a fighter: a player's from their crew, an AI's from whatever built it. A
// null label is none.
struct CrewExploit {
    const char* label = nullptr;
    CrewExploitKind kind = CrewExploitKind::None;
    int magnitude = 0;
};
inline CrewExploit crewExploit(const CrewDef* c) {
    if (!c || c->exploit.kind == CrewExploitKind::None) return {};
    return {c->exploit.name, c->exploit.kind, c->exploit.magnitude};
}

// A Cipher brace still up, waiting to harden: at its caster's next turn whatever no hit has used
// becomes DEF for the rest of the fight (Combat::hardenBrace).
struct HardeningBrace {
    int amount = 0;   // of `Combatant::guard`, the part a Cipher row put there
    int cap = 0;
};

// A combat participant. moves[0] is always the innate DEFAULT, so a pet is never actionless; the
// rest are its unlocked, equipped slots. All of it lasts one fight.
struct Combatant {
    const char* name = "";
    const char* spriteName = "";
    bool isSwarm = false;         // no sheet: drawn as a flock (CombatEnemy::isSwarm)
    int diffPips = 0;             // UI_DIFFICULTY_PIPS (enemy); 0 = player row
    int level = 0;
    bool hasLevel = false;        // false = unranked: the screen shows "???"
    int maxHealth = 0;
    int health = 0;
    // Before mods and levels: what a max-Health percentage is measured against (healthBody). 0 on a
    // fighter not built from a pet.
    int bodyHealth = 0;
    // FLOAT because a siphon steals a % of CURRENT speed, which int arithmetic truncates to 0 near
    // the floor.
    float speed = 0;
    int powerMultPct = 100;       // attack-power lean
    // As the fight started: the screen shows a siphon as the difference.
    int basePowerMultPct = 100;   // after the gamble roll
    float baseSpeed = 0;
    int fragMultPct = 100;        // loss-Frag multiplier
    int enemyDamageMultPct = 100; // a wild's offense; 100 for the player, bosses and Sims
    std::vector<const MoveDef*> moves;

    int defenseMultPct = 100;     // scales a DEFEND move's brace; 100 on enemies and Sims

    Stage stage = Stage::BootSector;
    // Set through setLine() only: the id and its passives are two halves of one fact. The turn
    // engine reads the passives and never a line's name.
    const char* line = nullptr;
    LinePassives linePassives = 0;
    // An unknown or null line clears both.
    void setLine(const ContentRegistry& reg, const char* lineId);

    // The creature it IS, for its authored clips. Null when built from a sprite-named spec
    // (makeEnemyCombatant), which is drawn on row 0.
    const CreatureDef* creature = nullptr;

    // The mods that stay live in the fight. One that only moves a base stat is folded into the
    // fields above (makePlayerCombatant).
    ModStateSet mods;
    // Every mod worn, live or folded, for the arena's mods to read across the fight. A copied one
    // (CopyRivalMods) is not listed.
    const ModDef* worn[kModSlots] = {};
    int wornCount = 0;
    bool wears(ModEffect kind) const;
    int wornMag(ModEffect kind) const;   // 0 when it wears none

    // What Signal Jammer is holding back, for `turns` more of this fighter's own.
    struct Jam {
        int turns = 0;
        LinePassives passives = 0;
        bool polymorphic = false;
    };
    Jam jam;

    // --- What stat investment earns (applyLevelStatPoints, core/model/stat_tiers.h) ---
    // 0 on a fighter short of the rung, so the fight reads them unconditionally.
    int pierceResistPct = 0;    // Defence T1: cuts an incoming attack's own armorPiercePct
    // % of an unspent brace that carries to the next hit. Everyone has the baseline; Defence T2
    // adds to it.
    int braceRetainPct = kBraceRetainBasePct;
    int backscatterPct = 0;     // Defence T3: % of what this wall absorbs, dealt back
    int piercePct = 0;          // Power T2: innate armour pierce
    int guardSmashPct = 0;      // Power T3: % of a target's brace this fighter's hits skip
    int firstStrikeMult = 1;    // Speed T1: the first hit of the fight, if this side lands it
    int speedPoints = 0;        // Speed T2 pays by the OPPONENT's points too (applySpeedRivalry)
    int adrenalinePerStep = 0;  // Speed T3: by CURRENT Health, so read live (effectiveSpeed)
    int ownHealthDamagePct = 0; // Health T2: % of own max Health added to each damaging hit
    int scrubPct = 0;           // Health T3: % of BASE Health healed at this fighter's turn start

    int defense = 0;            // DEF rating (defendedDamage); may go negative
    int baseDefense = 0;        // as the fight started

    // --- What the last hit met ---
    bool mirrorFired = false;   // negated: it did not happen, and none of its riders land
    // The Obfuscation pool took it WHOLE. The concussive riders (stun, scramble) stop with it; the
    // DoT does not, being the counter to an unbreakable bubble.
    bool poolAbsorbedHit = false;

    // The Backup Drive: a DEATH-SAVE and not a hit negator. Read only once the pet is down.
    bool itemShield = false;
    // Any value but None burns what is left of the drive's timer after the fight.
    enum class BackupUse : uint8_t {
        None,          // no drive was armed, or it was never needed
        Restored,      // spent, and the pet got back up
        Overwhelmed,   // spent, and half of max still wasn't enough: the pet went down
    };
    BackupUse backupUse = BackupUse::None;

    // Spent BEFORE the RAID Mirror mod, which is held for after its charges run out.
    CrewExploitState crewExploit;

    // --- The Exploit this side fires on its OWN initiative ---
    // For a fighter with nobody at the buttons: the TOURNAMENT arena's. Firing costs the turn, as
    // it does the player.
    CrewExploit autoExploit;
    ExploitCue autoExploitCue;   // checked on its own turn
    bool autoExploitFired = false;

    int guard = 0;              // the next hit's mitigation, from a defend move

    // --- The Obfuscation pool (Phishing) ---
    int shieldHp = 0;           // absorbs before Health, pops when overrun
    int trust = 0;              // how deep the con is, 0 with nobody hooked (kPhishTrustMax)
    // What Trust is worth now. A con kept through a break waits for the next bubble, and one behind
    // a bubble mended past whole waits for it to be worn back down.
    int liveTrust() const;
    int wholeBubble() const;    // what a new bubble holds
    int bubbleBackIn = 0;       // of this pet's turns, with the bubble down
    // What its defends have made of every bubble from here on (Combat::workOnBubble).
    int bubbleThickPct = 0;
    int bubbleSooner = 0;
    bool conCovered = false;    // the next break costs one Trust
    bool conDoubled = false;    // the next handover counts twice, if the bubble lasts that long
    int bubbleDot = 0;
    int bubbleDotTurns = 0;

    int dotPerTurn = 0;         // the DoT on this fighter, at each of its turn-starts
    int dotTurnsLeft = 0;

    int stackPowerBonus = 0;    // banked by Lockout-track hits, into the attack mult
    int stackDefenseBonus = 0;  // hardened from Cipher braces, into the DEF rating
    // What the next exchange uses: what a siphon or a rot left, and what the stack has banked.
    int livePower() const { return powerMultPct + stackPowerBonus; }
    float liveSpeed() const { return speed * (100 - clogPct) / 100; }
    int liveDefense() const { return defense + stackDefenseBonus; }

    // --- STUN, on the victim ---
    int lockedTurnsLeft = 0;    // turns it will burn doing nothing
    // One point per turn it froze, shed one per turn it acts: being chain-stunned buys the way out
    // (Combat::stunLands).
    int lockResist = 0;
    int lockResistFloor = 0;    // never sheds below this; a BOSS stands on one (kBossLockResist)
    int stunResistRating = 0;   // standing, from max-Health investment

    // SCRAMBLE, on the victim, and the only rider that costs the PLAYER: the A+C picker is
    // reordered and drawn in the Cant (ExploitPicker::legible). The auto-battle is untouched.
    int scrambleTurns = 0;

    // --- Ransom Note, on the ransomer (content_passives.h) ---
    int ransomPool = 0;
    int ransomTurnsLeft = 0;    // of THIS side's turns, until it is collected
    bool ransomStretched = false;   // the one held, or the next, has had its extra turn
    bool ransomArmed = false;   // re-rolled at each of its turns; while up, a hit is held
    HardeningBrace hardening;

    // Armed Trojan traps. An incoming attack springs the top one.
    const MoveDef* trojanTraps[kTrojanTrapCap] = {};
    int trojanTrapCount = 0;
    const MoveDef* sleeper = nullptr;   // waiting for the rival to take a turn without hitting
    int backdoorMarks = 0;      // toward kBackdoorMarks, on the Trojan

    // Worm replicas, packed: a dead one is swapped out, which frees its slot.
    WormReplica wormReplicas[kWormReplicaSlots] = {};
    int wormReplicaCount = 0;
    const MoveDef* swarmRow = nullptr;   // what made the last one, and what the swarm grows by
    int clogPct = 0;                     // Speed lost to the rival's attackers (Combat::clogSpeeds)

    int lastMoveIdx = -1;       // never cast twice running
    uint32_t heldMoves = 0;     // a bit per slot the rival's ransom has locked: not to be picked
    bool holds(int slot) const { return heldMoves >> slot & 1u; }
    int heldCount() const;
    const MoveDef* lastCast = nullptr;   // what it last landed, as rolled (MoveDef::replays)
    int channelMoveIdx = -1;    // mid-channel move (-1 = not channelling)
    int channelLeft = 0;        // turns until the channel detonates

    // --- Metamorphic ---
    // One pool per SLOT, parallel to `moves`: each wildcard row names its own pair of lines. Empty
    // on an ordinary slot, so any move index is safe.
    std::vector<WildPool> wildPools;
    // The distinct moves cast, which POLYMORPH pays for. Fixed, since a fight must not reach the
    // heap: past the cap a cast is not recorded and does not pay.
    const MoveDef* absorbed[kPolymorphAbsorbCap] = {};
    int absorbedCount = 0;      // what its page calls Learned
    // Chimera Splice as this fight has made it (learnTrait). No id on a fighter that has none.
    MoveDef chimera{};
    bool chimeraSeen = false;   // cast at least once
    // The line it is passing for, which owns whatever is on its pips (wearLine). Ransomware has no
    // count of its own to keep them in until a ransom begins, so they wait here.
    LinePassives disguise = 0;
    int ransomPips = 0;
    uint32_t effectsSeen = 0;   // the distinct effect KINDS cast (moveEffectMask)
    // Set when any slot holds a wildcard: the passive is gated on this and not on a line.
    bool polymorphic = false;

    // --- Chained moves (MoveDef::chainNextId) ---
    // The step each slot hands off to, parallel to `moves`, or nullptr. Resolved at build
    // (resolveChains), so a turn never needs a registry.
    std::vector<const MoveDef*> chainFollow;
    // The slot whose step is COMMITTED to the next turn, or -1. It bypasses the move roll: a chain
    // waiting on a second random pick would almost never complete.
    int chainSlot = -1;

    // Burn the armed drive for half of max Health (Combat::checkOutcome). No guarantee: a deep
    // enough hole still leaves it under 0.
    void restoreFromBackup();

    // Never past the ceiling.
    void heal(int hp) {
        health += hp;
        if (health > maxHealth) health = maxHealth;
    }
};

// The rank of that move's power among the DISTINCT Attack powers in `moves`, weakest 1. 0 for a
// Defend or an out-of-range slot.
int attackPowerRank(const std::vector<const MoveDef*>& moves, int moveIdx);

// 0..100, never below 1: the odds a stun aimed at `c` now would land (Combat::stunLands).
int stunLandPct(const Combatant& c);

// What a Phishing theft of `pct` comes to: times its Trust, and scaled by Power (kPhishStartPowerPct).
int conTakes(const Combatant& c, int pct);

// 0..kLedgerGrudgeMaxPct: how much of Extortion Ledger's bonus the held pool pays. Against the
// stage body, so it is how DEEP the pool is and not how levelled the pet.
int ledgerGrudgePct(const Combatant& c);

// 0..100. Only a fighter that is down reads 0.
int healthPct(const Combatant& c);

// The stage body, or the whole max Health of a fighter not built from a pet.
int healthBody(const Combatant& c);

// Speed T2, once per fight and once both stand together (Combat::begin): a Combatant built alone
// cannot know it is the slower.
void applySpeedRivalry(Combatant& a, Combatant& b);

// Initiative INCLUDING what missing Health is paying, before any clog. `speed` stays the fighter's
// own stat, which siphons move.
float effectiveSpeed(const Combatant& c);

// What each banks toward its next turn. The faster gets 1 + lead * lead turns to the slower's one
// (kSpeedTurnsMax), the lead being how much faster it is as a share of the slower's speed: an edge between equals, and
// a rout between pets that never belonged together. A turn is worth more than a stat point, so
// dealing them in plain proportion made Speed the only stat to train. Defence's curve flattens the
// big leads and keeps the small ones, which is the wrong way round here.
struct Pace {
    float a, b;
};
Pace turnPace(const Combatant& a, const Combatant& b);

} // namespace mal
