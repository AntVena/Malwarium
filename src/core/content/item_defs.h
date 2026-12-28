// item_defs.h: an item, what using it does, and the pools it is drawn from.
#pragma once

#include <cstdint>

#include "core/content/level_stat.h"

namespace mal {

// Bump it when an item needs more. Unused slots stay Kind::None.
inline constexpr int kMaxItemEffects = 4;

// One lever an item pulls on the PET when used in ITEMS (Game::applyItemEffects). Its magnitude is
// HERE, never in tunables. What other systems pull is a field of ItemDef.
struct ItemEffect {
    enum class Kind : uint8_t {
        None = 0,
        Hunger,           // may be negative: Null Noodles' "negative eating"
        // For EACH stacking food eaten since the pet last lost a Hunger point to decay, this one
        // included: a fourth Polltato in one sitting is worth four.
        HungerStacking,
        Happy,
        HappyToward50,    // toward 50% and never past it, so it numbs or lifts
        Frag,             // negative de-frags
        RemoveCareMistakeOnce,    // once per lifetime
        ClearMistakeShieldOnce,   // shields the next care mistake; once per lifetime

        // --- The USB port: each waits for the pet's next evolution (isUsbEffect) ---
        ForceTrojanDivert,        // certain, for a pet with somewhere to divert to
        // Whatever the care record says (Pet::pathBranch). The two share one slot. Neither
        // rescues a DYING pet: 5/5 is a death, not a branch.
        ForceEvolveBranchGood,
        ForceEvolveBranchBad,
        // The stage runs `magnitude` times LONGER and every XP award pays that many times MORE.
        // The late one also plugs in at SCRIPT, where the clock costs DOUBLE the factor it pays
        // (Pet::stageDwellMs): a whole raise was aimed at that branch.
        ArmEvolveSoak,
        ArmEvolveSoakLate,
        // Not consumed: no boundary arrives while it is in. It takes an Eject-USB, the rack or a
        // new egg.
        ArmEvolveHold,
        ClearUsbPort,             // the one device a locked port still takes

        // For `magnitude` MINUTES the next hit in combat is negated and heals the pet to at least
        // half, which spends it. Re-arming refreshes the timer.
        ArmCombatShieldBuff,

        // --- Endless gear: each arms a run of the row's `zone` (DepthArming, ZoneGear) ---
        ArmDepthMultiplier,       // a win advances the depth by `magnitude`; the latest replaces
        SetStartDepth,            // the next run only
        SetStartDepthToBest,      // the next run starts at THIS PET's best depth

        // --- For life: once per pet, and frozen with it on the rack (pet_upgrades.h) ---
        BandwidthRegenBonusMin,   // `magnitude` minutes off the regen interval, to a floor
        // Off-level points: they fight beside the earned ones, and neither the level nor a stat
        // picker can see them.
        StatPointPower,
        StatPointDefense,
        StatPointSpeed,
        StatPointHealth,
        XpRateBonusPct,           // on every XP award this pet takes

        Bandwidth,                // into the live pool, up to its ceiling
        ClearReplicationGhost,    // what an AV scan does, without the scan's chance to fail
        CutIncubationMin,         // eggs only; never past the stretch cracked by hand

        // +`magnitude`% on the XP and Bits of every win of the run: skipping the easy depths would
        // otherwise only leave a player with less to show. Each lives and dies with the effect it
        // rides on, whose applier zeroes the slot, so it is listed AFTER that one on the row.
        StartDepthPayPct,         // beside a start depth, for the run it starts
        DepthStepPayPct,          // beside a depth multiplier
    };
    Kind kind = Kind::None;
    int magnitude = 0;
    int zone = 0;   // which of kEndlessZones a depth effect arms
};

// Common..Epic: the drop weight of a row that names none of its own (ItemDef::dropWeight).
inline constexpr int kItemRarityDropWeight[4] = {50, 30, 15, 5};  // Common..Epic

// One row of a drop pool, drawn by drawLoot (core/app/loot.h). Only an entry scarcer or commoner
// HERE than elsewhere carries a weight.
struct LootEntry {
    const char* id;
    int weight = 0;   // 0 = use the item's own dropWeight
};

// What a perishable turns into, and how likely that is each time a bite disturbs the pantry
// (Game::rollPantrySpoilage): one unit per held stack at most. No clock, so a stack stays a count
// and nothing turns while the player is away.
struct SpoilDef {
    const char* into = nullptr;  // item id this becomes (nullptr = imperishable)
    int pct = 0;                 // percent chance per disturbance, per held stack
};

// What a Use::OpenContainer row pays, and how the walk comes by it.
struct CacheDef {
    int bits = 0;                       // Bits paid on Open
    int draws = 0;                      // draws taken from `pool`
    int drawChancePct = 100;            // % chance EACH draw actually yields (100 = always)
    const LootEntry* pool = nullptr;    // the weighted item pool draws come from
    int poolSize = 0;
    // In the walk's cache-find roll. 0 is never found, only handed over.
    int findWeight = 0;
    // % chance an Open also yields a mod, of any tier.
    int modChancePct = 0;
};

struct ItemDef {
    // The inventory's group order and the ITEMS filter. Never saved, so a row can be re-banded. A
    // Buff acts on the PET; a Tool is a lever over a SYSTEM the pet is in (the evolution router, a
    // depth ladder, the stat table), and leaves it the same creature. Either can be carried.
    enum class Type { Food, Buff, Tool, Quest };
    enum class Rarity { Common, Uncommon, Rare, Epic };
    // Elsewhere the detail screen disables Use and says where it applies.
    enum class Context { Anytime, LockoutOnly, PreEncounter };
    // Spent DURING the walk, from its warp picker: to the area's shops, or to a safe rest.
    enum class WalkWarp { None, Shop, SafeRest };
    // What B does in ITEMS, when nothing refuses it.
    enum class Use {
        Consume,         // spent, and its effects land
        OpenContainer,   // a Sealed Cache, opened for its draw
        Rollback,        // the stat picker, to shed a point
        Repartition,     // the two-step one, to MOVE a point
        DecryptEgg,      // a bite off an egg's incubation
        PlayCryptogram,  // a DECRYPTOGRAM board
        GuaranteeDefrag, // spent by a TOOL DEFRAG in MAINT, never from ITEMS
    };
    // The ITEMS type-picker's tile. `Derive` reads it off `type`; a Quest row that is really a key
    // says Keys, since nothing else on the row does. Read it through itemCategory().
    enum class Category { Derive, Food, Buffs, Keys, Tools };

    const char* id;
    const char* displayName;
    Type type;
    Rarity rarity;
    // The effect itself, not a hint. A TEMPLATE over this row's own numbers: `{hunger}`, `{heal}`,
    // `{depth}` (effect_text.h).
    const char* effect;
    Context context;
    ItemEffect effects[kMaxItemEffects] = {};
    // --- What other systems do with it ---
    int combatHeal = 0;      // Health, from the fight's Exploit picker; > 0 puts it there
    int preEncounterXp = 0;  // > 0 bypasses a wild encounter for this much XP
    // What the 'Pedia lists, and 0 where nothing sells it. What a shop CHARGES is its own
    // ShopListingDef::bitsPrice.
    int bitsPrice = 0;
    WalkWarp walkWarp = WalkWarp::None;
    Use use = Use::Consume;
    Category category = Category::Derive;
    // Against its pool-mates, wherever it is pooled. 0 is its rarity's (kItemRarityDropWeight); a
    // pool can override it for itself (LootEntry::weight).
    int dropWeight = 0;
    CacheDef cache = {};
    SpoilDef spoil = {};
};

// Rows a reader opens together, in items/<id>.h, listed once in items/item_families.h. Nothing keys
// off the family id.
struct ItemFamily {
    const char* id;
    const ItemDef* rows;
    int count;
};

// Used up for good by the pet that takes it: only a new egg gets it back. ForceTrojanDivert is NOT
// one: the next evolution consumes it, and a second Ambig-USB is a real use.
constexpr bool isOncePerPetLifetime(ItemEffect::Kind k) {
    return k == ItemEffect::Kind::RemoveCareMistakeOnce ||
           k == ItemEffect::Kind::ClearMistakeShieldOnce ||
           k == ItemEffect::Kind::BandwidthRegenBonusMin ||
           k == ItemEffect::Kind::StatPointPower ||
           k == ItemEffect::Kind::StatPointDefense ||
           k == ItemEffect::Kind::StatPointSpeed ||
           k == ItemEffect::Kind::StatPointHealth ||
           k == ItemEffect::Kind::XpRateBonusPct;
}

// Something the pet's port HOLDS rather than something it eats: every one steers the next
// evolution.
constexpr bool isUsbEffect(ItemEffect::Kind k) {
    return k == ItemEffect::Kind::ForceTrojanDivert ||
           k == ItemEffect::Kind::ForceEvolveBranchGood ||
           k == ItemEffect::Kind::ForceEvolveBranchBad ||
           k == ItemEffect::Kind::ArmEvolveSoak ||
           k == ItemEffect::Kind::ArmEvolveSoakLate ||
           k == ItemEffect::Kind::ArmEvolveHold ||
           k == ItemEffect::Kind::ClearUsbPort;
}

constexpr bool itemIsUsb(const ItemDef& d) {
    for (const ItemEffect& e : d.effects)
        if (isUsbEffect(e.kind)) return true;
    return false;
}

// The factor of either soak, or 0.
constexpr int itemEvolveSoakFactor(const ItemDef& d) {
    for (const ItemEffect& e : d.effects)
        if (e.kind == ItemEffect::Kind::ArmEvolveSoak ||
            e.kind == ItemEffect::Kind::ArmEvolveSoakLate)
            return e.magnitude;
    return 0;
}

constexpr bool itemSoakReachesScript(const ItemDef& d) {
    for (const ItemEffect& e : d.effects)
        if (e.kind == ItemEffect::Kind::ArmEvolveSoakLate) return true;
    return false;
}

constexpr bool itemEjectsUsbPort(const ItemDef& d) {
    for (const ItemEffect& e : d.effects)
        if (e.kind == ItemEffect::Kind::ClearUsbPort) return true;
    return false;
}

// The stat (LevelStat) an off-level point lands in, or -1 for any other kind.
constexpr int statPointEffectIndex(ItemEffect::Kind k) {
    switch (k) {
        case ItemEffect::Kind::StatPointPower:   return statIndex(LevelStat::Power);
        case ItemEffect::Kind::StatPointDefense: return statIndex(LevelStat::Defense);
        case ItemEffect::Kind::StatPointSpeed:   return statIndex(LevelStat::Speed);
        case ItemEffect::Kind::StatPointHealth:  return statIndex(LevelStat::Health);
        default: return -1;
    }
}

// Does using this item spend something this pet can never have again?
inline bool itemIsOncePerPetLifetime(const ItemDef& d) {
    for (const ItemEffect& e : d.effects)
        if (isOncePerPetLifetime(e.kind)) return true;
    return false;
}

inline int itemDropWeight(const ItemDef& d) {
    if (d.dropWeight > 0) return d.dropWeight;
    const int r = static_cast<int>(d.rarity);
    return (r >= 0 && r < 4) ? kItemRarityDropWeight[r] : 1;
}

// The inventory's order, by how often a band is reached for.
inline int itemTypeOrder(ItemDef::Type t) { return static_cast<int>(t); }

inline const char* itemTypeName(ItemDef::Type t) {
    switch (t) {
        case ItemDef::Type::Food: return "FOOD";
        case ItemDef::Type::Buff: return "BUFFS";
        case ItemDef::Type::Tool: return "TOOLS";
        case ItemDef::Type::Quest: return "QUEST";
    }
    return "?";
}

// Tool and Quest share a tile: TOOLS answers "what can I reach for".
inline ItemDef::Category itemCategory(const ItemDef& d) {
    if (d.category != ItemDef::Category::Derive) return d.category;
    switch (d.type) {
        case ItemDef::Type::Food: return ItemDef::Category::Food;
        case ItemDef::Type::Buff: return ItemDef::Category::Buffs;
        case ItemDef::Type::Tool: return ItemDef::Category::Tools;
        case ItemDef::Type::Quest: return ItemDef::Category::Tools;
    }
    return ItemDef::Category::Tools;
}

// Any food, since the demand is hunger, and any row whose context says it is for one.
inline bool itemResolvesLockout(const ItemDef& d) {
    return d.type == ItemDef::Type::Food || d.context == ItemDef::Context::LockoutOnly;
}

inline const char* rarityName(ItemDef::Rarity r) {
    switch (r) {
        case ItemDef::Rarity::Common: return "COMMON";
        case ItemDef::Rarity::Uncommon: return "UNCOMMON";
        case ItemDef::Rarity::Rare: return "RARE";
        case ItemDef::Rarity::Epic: return "EPIC";
    }
    return "?";
}

}  // namespace mal
