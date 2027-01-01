// mod_defs.h: a mod, and the effect it has on a fight.
#pragma once

#include <cstdint>
#include <cstring>

#include "core/content/item_defs.h"  // ItemDef::Rarity

namespace mal {

// What a mod does in a fight, sized by ModDef::magnitude and magnitude2.
enum class ModEffect : uint8_t {
    None = 0,
    PowerPct,        // +magnitude% attack power
    Defense,         // +magnitude DEF rating
    MaxHealth,       // +magnitude max Health, and starting Health
    Speed,           // +magnitude initiative, for magnitude2% of attack power
    PostBattleBits,  // +magnitude Bits after a won encounter
    RaidMirror,      // negates one fatal hit, then is spent
    FatigueFragCut,  // magnitude% off the battle-fatigue Frag tax
    Thorns,          // magnitude damage to any attacker that lands
    DeathBlast,      // magnitude damage to the enemy on the pet's KO
    MaxHitCapPct,    // no single hit exceeds magnitude% of max Health
    // A hit of magnitude% of max Health or more defers magnitude2% of itself to the victim's next
    // turn-start. It buys a turn and reduces nothing: the debt can KO on its own.
    LoadBalance,
    WatchdogClamp,   // an incoming STUN lasts at most magnitude turns
    FaradayCut,      // magnitude% off incoming DoT; 100 is immune
    // Every hit ignores magnitude% of the target's DEF rating and brace, as MoveDef::armorPiercePct
    // does. It multiplies with a move's own, so no stack reaches "no defence".
    ArmorPiercePct,
    // magnitude Health at the start of each of the pet's turns. AFTER the turn's deferred debt and
    // DoT, and only if it survived them: a heal ahead of the tick would be a second Faraday Cage.
    RegenPerTurn,

    // --- Build-arounds ----------------------------------------------------------
    // Attack moves are ranked by power, weakest 1, ties sharing: the fight's first damaging hit is
    // multiplied by its move's rank.
    FirstStrikeRankMult,
    AttackCountPowerPct,  // +magnitude% attack power PER equipped Attack move
    DefendCountDefense,   // +magnitude DEF rating PER equipped Defend move
    FirstHitCutPct,       // the first hit taken each fight is cut by magnitude%
    LowHealthPowerPct,    // at or under magnitude% Health, +magnitude2% attack power
    GambleBattlePowerPct, // magnitude% of the time, +magnitude2% attack power all fight
    ConditionalThorns,    // Thorns, but only at or under magnitude2% Health
    ScrambleWard,         // the A+C picker stays legible through MoveDef::scrambleTurns

    // --- Line build-arounds -------------------------------------------------------
    // Each amplifies one line's passive (content_passives.h), so off that line it would do nothing:
    // ModDef::requiresLine gates it.
    StealAmplifyPct,      // Phishing: +magnitude% on all a hooked rival loses, lured or handed over
    BackdoorFoothold,     // Trojan: this many Backdoor marks never close
    // Ransomware: magnitude DEF rating, and magnitude2% attack power while a pool is held.
    ExtortionLedger,
    ReplicaWorthPct,      // Worm: a copy is worth magnitude% more, in Health or damage
    // Metamorphic: an EFFECT KIND not yet cast this fight (moveEffectMask) pays magnitude of
    // Polymorph's points. Polymorph counts distinct MOVES, so plain swings pay this nothing.
    PolymorphEffectPct,

    // --- What a line gets on top (ModDef::lineEffect) ------------------------------
    // Each ADDS to what the line already has, so none of them can undo a move that does the same.
    OpeningTraps,         // Trojan: this many traps set at the bell (kOpeningTrap)
    DeeperStrips,         // Trojan: every strip takes magnitude more DEF
    CopyThorns,           // Worm: its thorns answer a hit on a copy too
    OpeningCopies,        // Worm: this many copies on the rival at the bell (kOpeningCopy)
    MoreLockedTricks,     // Ransomware: a new ransom locks this many more trick moves
    // Phishing: the fight's first hook adds this much more Trust, and takes magnitude2% max Health.
    FirstHookTrust,
    RegrownTrust,         // Phishing: a bubble that grows back adds this much Trust
    // Phishing: none of an attack gets past the bubble it breaks, and new ones come magnitude2
    // turns sooner.
    BubbleNoSpill,
    HandoverMaxHealthPct, // Phishing: each handover takes this % of max Health too, for each Trust
    OpeningLessons,       // Metamorphic: this many common moves already learned at the bell

    // --- The arena's --------------------------------------------------------------
    // Each reads something only a PET brings to a fight (mods, a line passive, a stat worth
    // stealing), so a malbeast gives it nothing to work with.
    RivalModPowerPct,     // +magnitude% attack power per mod the other pet wears
    StealGuardPct,        // every steal aimed at the pet takes magnitude% less
    PassiveJam,           // the other pet's line passive sleeps through its first magnitude turns
    CopyRivalMods,         // also wears a copy of each of the other pet's mods it could use
};

// A mod is PERMANENT: consumed on equip, and overwriting it discards it. Three independent axes:
// `rarity` weighs its drop, `powerTier` picks the area that drops it, `equipLevel` is the pet level
// it needs.
struct ModDef {
    // SAVE identity: the pool is stored as a count per wire number. Never reused and never
    // renumbered; a row may move or be retired.
    int wire;
    const char* id;          // stable id, e.g. "firewall_patch"
    const char* displayName; // e.g. "Firewall Patch"
    const char* effectTag;   // short tag shown on the slot row, e.g. "+DEF" / "1-SHOT"
    const char* effect;      // concrete effect text for the picker (not a hint);
                             // a template over this row: {mag}/{mag2}/{bonus}/
                             // {magBonus} (effect_text.h)
    bool oneShot;            // consumed when it triggers in play (UI just flags it)
    ItemDef::Rarity rarity = ItemDef::Rarity::Common;  // drop WEIGHT in an area table
    int powerTier = 1;                 // 1..N ladder depth → which area's pool drops it
    // 0 to kModEquipLevelMax. Its own number and not read off `powerTier`: areas are too few to
    // gate the level range. The two agree in order (test_mod_equip_ladder_is_ordered_and_dense).
    int equipLevel = 0;
    ModEffect effectKind = ModEffect::None;  // structured combat effect (data-driven)
    int magnitude = 0;                 // effect-specific units (%, flat HP, Bits, ...)
    int magnitude2 = 0;                // secondary knob (Overclock's power cost, ...)
    const char* line = nullptr;        // optional line AFFINITY (bonus on match; not a lock)
    int affinityBonus = 0;             // +magnitude added when the pet's line == `line`
    // Only a pet of this line may EQUIP it (modFit, core/model/mod_fit.h). It drops for anyone.
    const char* requiresLine = nullptr;
    // What a pet of `line` or `requiresLine` gets besides the bigger number.
    ModEffect lineEffect = ModEffect::None;
    int lineMagnitude = 0;
    int lineMagnitude2 = 0;
};

inline bool modFavours(const ModDef& m, const char* petLine) {
    const char* own = m.line ? m.line : m.requiresLine;
    return own && petLine && std::strcmp(own, petLine) == 0;
}

inline int modEquipLevel(const ModDef& m) { return m.equipLevel; }

// With its affinity bonus when the lines match.
inline int modMagnitudeFor(const ModDef& m, const char* petLine) {
    return m.magnitude + (modFavours(m, petLine) ? m.affinityBonus : 0);
}

}  // namespace mal
