// operator.h: the Operator record (CONTRIBUTING, "Where state lives"): the player, across every
// pet. Game holds it as Player::op.
//
// Every part lasts until WIPE EVERYTHING replaces the whole record (Game::wipeDeviceProgress).
// Operator::saved and Operator::loaded (operator_save.cpp) are its only mapping to the save.
//
// In app/ and not model/, since the Rig Shop table it reads (game_rig_shop.h) is an app-layer
// header.
#pragma once

#include <algorithm>
#include <cstdint>
#include <vector>

#include "tunables.h"   // kHackerTagMax, kStartBits
#include "core/app/game_rig_shop.h"
#include "core/content/content_achievements.h"   // kAchievementWireCap
#include "core/content/content_arcade.h"         // kArcadeMaxCabinets
#include "core/content/content_quotes.h"         // kQuoteStateBytes
#include "core/content/areas/area_defs.h"        // kAreaCount, kSubAreasPerArea
#include "core/content/recipe_wire.h"            // kMergeRecipeWireCap
#include "core/content/story.h"                  // kStoryWireCap
#include "core/is_index.h"
#include "core/model/arcade_run.h"               // ArcadeTally
#include "core/model/cant.h"                     // SigilSet
#include "core/model/cryptogram.h"               // CryptogramTier
#include "core/model/flag_run.h"                 // FlagLock
#include "core/model/gear_loadout.h"
#include "core/model/loadout.h"
#include "core/model/save.h"
#include "core/model/wild_roster.h"              // kWildMalbeastCount
#include "core/model/wire_set.h"
#include "core/render/scene_id.h"

namespace mal {

class ContentRegistry;
struct CreatureDef;
struct EggLineDef;
struct ItemDef;

// The one-time onboarding tips. The value is its bit in OperatorReveals::tipsSeen: append, never
// renumber or reuse.
enum class Tip : uint8_t {
    HatchDecrypt = 0,     // the Ransomware egg's DISK DECRYPTION
    HatchClutch = 1,      // the Phishing egg's Clutch Pick
    HatchIsolation = 2,   // the Worm egg's Isolation Protocol
    HatchChroma = 3,      // the Metamorphic egg's CHROMATOPHORE
    MenuOpened = 4,       // the carousel has been summoned at least once
    CareFed = 5,          // the first time FED's "!" is up when the menu opens
    CareFrag = 6,         // ...FRAG's (or a ghost's)
    CareHappy = 7,        // ...HAPPY's
    FirstWalk = 8,        // the first walk the player arms from EXPL
    FirstError = 9,       // the first care error a pet has taken
    NearTheLine = 10,     // a pet one error short of failing (kCareDying - 1)
    FirstCache = 11,      // the first sealed cache or Decryptogram in the bag
};
inline constexpr int kTipWireCap = 32;   // bits in the persisted set

// At least +1 while there is a bonus, or a small value would make the purchase look inert.
inline int applyBonusPct(int value, int pct) {
    if (pct <= 0 || value <= 0) return value;
    return value + std::max(1, value * pct / 100);
}

// Everything bought on the Rig Shop, and the switches over its SERVICES. By RigRow, a level being
// its purchase count.
struct RigAccount {
    int level[kMaxRigUpgrades] = {};
    // Stored so that zero reads as every bought service running, at YES, which is what a save older
    // than the switches means.
    static_assert(kMaxRigUpgrades <= 32, "servicesOff is one bit per rig row");
    uint32_t servicesOff = 0;   // set = an owned service switched off
    uint32_t servicesAsk = 0;   // set = an askable service at ASK; read while not off
    // By MergeRecipe::wire, and only through the pair below. Won off the Decryptogram and never
    // bought, but the save writes it with the Hub's row.
    WireSet<kMergeRecipeWireCap> recipesOwned;
    bool recipeOwned(int recipeIndex) const;   // by kMergeRecipes row
    bool grantRecipe(int recipeIndex);         // true when it was not already known

    bool owned(int row) const { return level[row] > 0; }

    // What the counted rows come to.
    int bandwidthMax() const {
        return kBandwidthMax + level[kRigRowBandwidth] * kBandwidthUpgradeStep;
    }
    int modStorageCap() const { return modCopyCap(level[kRigRowModStorage]); }   // of ONE mod
    int rackSlots() const { return kRackSlots + level[kRigRowRackSlot]; }
    int combatBitsBonusPct() const {
        return level[kRigRowScraping] * kScrapingClusterPctPerLevel;
    }
    int cacheBitsBonusPct() const { return level[kRigRowDataMining] * kDataMiningPctPerLevel; }
    int applyCombatBitsBonus(int bits) const { return applyBonusPct(bits, combatBitsBonusPct()); }
    int applyCacheBitsBonus(int bits) const { return applyBonusPct(bits, cacheBitsBonusPct()); }
    // The Hunger that Passive XP Farming still counts above.
    int hungerXpThreshold() const {
        return kHungerXpBaseThreshold - level[kRigRowHungerXpWindow] * kHungerXpWindowStepPct;
    }
    // A pet at this Hunger or above fights for more XP.
    int combatXpWindowThreshold() const {
        return kCombatXpBaseThreshold - level[kRigRowCombatXpWindow] * kCombatXpWindowStepPct;
    }
    int combatXpBonusPct(int hunger) const {
        return hunger < combatXpWindowThreshold()
                   ? 0
                   : level[kRigRowCombatXpPct] * kCombatXpPctPerLevel;
    }

    // Anything left to buy on `row`. The cursor, the render loop and Game::buyRigUpgrade all defer
    // to it.
    bool offered(int row) const {
        return isIndex(row, kRigUpgradeCount) &&
               level[row] < kRigUpgrades[row].maxLevel;
    }
    // Of the next purchase.
    int costFor(int row) const {
        const RigUpgradeDef& d = kRigUpgrades[row];
        return rigUpgradeCost(d.costStart, level[row], d.curve, d.costStep);
    }

    // A SERVICE acts between events without being asked. Owning one is a purchase and running it a
    // switch, because it spends the player's Bits or a decision they might want back: an effect
    // asks featureActive and never the level.
    bool serviceOwned(int row) const {
        return isIndex(row, kRigUpgradeCount) && kRigUpgrades[row].service &&
               level[row] > 0;
    }
    // Owned, and not switched off. A row that is no service has no switch. ASK counts as live: it
    // runs and hands the decision back.
    bool featureActive(int row) const {
        if (!isIndex(row, kRigUpgradeCount) || level[row] <= 0) return false;
        if (!kRigUpgrades[row].service) return true;
        return (servicesOff & (1u << row)) == 0;
    }
    ServiceMode serviceMode(int row) const {
        if (!featureActive(row)) return ServiceMode::Off;
        if (kRigUpgrades[row].askable && (servicesAsk & (1u << row)) != 0)
            return ServiceMode::Ask;
        return ServiceMode::On;
    }
    // An askable one answers "use them for me?".
    const char* serviceWord(int row) const {
        const ServiceMode m = serviceMode(row);
        if (!kRigUpgrades[row].askable) return m == ServiceMode::Off ? "OFF" : "ON";
        return m == ServiceMode::On ? "YES" : m == ServiceMode::Ask ? "ASK" : "NO";
    }
    // In table order. Returns how many.
    int serviceRows(int (&out)[kRigUpgradeCount]) const {
        int n = 0;
        for (int i = 0; i < kRigUpgradeCount; ++i)
            if (serviceOwned(i)) out[n++] = i;
        return n;
    }
    // Whether the SHOP carries its SERVICES head slot, which never opens an empty board.
    bool servicesOffered() const {
        for (int i = 0; i < kRigUpgradeCount; ++i)
            if (serviceOwned(i)) return true;
        return false;
    }
    // The head slot's "2/3 ON".
    int servicesRunning() const {
        int n = 0;
        for (int i = 0; i < kRigUpgradeCount; ++i)
            if (serviceOwned(i) && featureActive(i)) ++n;
        return n;
    }
    // On/Off, or YES -> ASK -> NO -> YES. False on a row that is not an owned service.
    bool toggleService(int row);
};

// The lifetime counts.
struct OperatorTallies {
    int bossWins = 0;       // boss rounds won; a gauntlet round counts as one
    // Cleared by hand in MAINT.
    int stackerWins = 0;
    int tourneyWins = 0;    // ROCK THE DOCK brackets taken
    int pvpWins = 0;        // LINK duels won, counted at the verdict
    int mergesCooked = 0;   // dishes cooked at the MERGE HUB
    int flagsTaken = 0;     // handshake flags won off their holder
    int flagsDefended = 0;  // flags kept through a duel
    int flagsHeld = 0;      // flags held for their whole window
    // By content_arcade.h's index order.
    ArcadeTally arcade[kArcadeMaxCabinets];
    // Two bits per QuoteDef::wire, only through the pair below. A row past kQuoteWireCap reads
    // Hard, never played.
    uint8_t quoteStates[kQuoteStateBytes] = {0};
    CryptogramTier quoteTier(int quoteIndex) const;   // by quotes() row
    void setQuoteTier(int quoteIndex, CryptogramTier t);
    int quotesSolved() const;

    // A cabinet still locked is absent from GAMES, not greyed.
    bool cabinetOffered(int row) const;
    // The offered ones, in table order. Returns the count.
    int cabinetsOffered(int (&out)[kArcadeMaxCabinets]) const;
    // The HOT cabinet, a roster index: a win there pays a cache, and moves it to another offered
    // one, `favourite` (the pet's) twice as often as another. It waits until it is won, so nothing
    // is lost by staying away.
    int hotCabinet = 0;
    void moveHotCabinet(uint32_t roll, int favourite = -1);
};

struct OperatorReveals {
    // FACED in combat but never raised.
    std::vector<const CreatureDef*> seenCreatures;
    // By roster row (wild_roster.h's wildMalbeastId).
    WireSet<kWildMalbeastCap> malbeastsSeen;
    WireSet<kWildMalbeastCap> malbeastsDefeated;
    // By AchievementDef::wire, so the catalogue can be regrouped. `notified` is apart so an update
    // that awards a back catalogue announces every row.
    WireSet<kAchievementWireCap> achEarned;
    WireSet<kAchievementWireCap> achNotified;
    bool earned(const AchievementDef& d) const { return achEarned.has(d.wire); }
    bool earned(const char* achievementId) const;
    // Whether a row this achievement gates is open. A row with no gate always is.
    bool opens(const char* gatedBy) const { return !gatedBy || earned(gatedBy); }
    // The rows earned with no banner shown yet.
    WireSet<kAchievementWireCap> unannounced() const;
    // By StoryChapterDef::wire. A chapter fires once on this device, however many pets walk past
    // it.
    WireSet<kStoryWireCap> storyRead;
    bool chapterRead(const StoryChapterDef* c) const { return c && storyRead.has(c->wire); }
    int chaptersRead() const;
    WireSet<kTipWireCap> tipsSeen;      // one bit per Tip

    bool creatureSeen(const char* id) const;
    bool tipSeen(Tip t) const { return tipsSeen.has(static_cast<int>(t)); }
    void setTipSeen(Tip t) { tipsSeen.add(static_cast<int>(t)); }
};

// Where auto-progress goes from a sub-area whose wins are met.
struct LadderStep {
    enum class To : uint8_t { Walk, SubBoss, AreaBoss };
    To to;
    int area;
    int sub;
};

// How far up the EXPL ladder the operator has fought, and the Titles that awards.
struct OperatorWorld {
    bool sectorCleared[kAreaCount] = {};   // the area's gauntlet beaten
    bool subCleared[kAreaCount][kSubAreasPerArea] = {};        // the sub-area's boss beaten
    // The streak that opens it is run state and not kept.
    bool subBossUnlocked[kAreaCount][kSubAreasPerArea] = {};
    uint32_t titlesUnlocked = 0;   // bit i = area i's Title
    int equippedTitle = -1;        // the shown Title's area, or -1 for none

    bool areaCleared(int a) const { return isIndex(a, kAreaCount) && sectorCleared[a]; }
    bool subAreaCleared(int a, int s) const {
        return isIndex(a, kAreaCount) && isIndex(s, kSubAreasPerArea) && subCleared[a][s];
    }
    bool subBossReady(int a, int s) const {
        return isIndex(a, kAreaCount) && isIndex(s, kSubAreasPerArea) &&
               subBossUnlocked[a][s];
    }
    bool titleUnlocked(int a) const {
        return isIndex(a, kAreaCount) && (titlesUnlocked & (1u << a)) != 0;
    }
    int areasCleared() const;
    int subAreasCleared() const;

    bool areaOpen(int a) const { return ladderAreaOpen(a, sectorCleared); }
    bool zoneOpen(int zone) const {   // an index into kEndlessZones
        return isIndex(zone, kEndlessZoneCount) &&
               ladderZoneOpen(*kEndlessZones[zone], sectorCleared);
    }
    // Every sub-area cleared, and the area itself not yet.
    bool areaBossReady(int a) const;
    // One already cleared never re-arms its boss.
    void openSubBoss(int a, int s) {
        if (isIndex(a, kAreaCount) && isIndex(s, kSubAreasPerArea) && !subCleared[a][s])
            subBossUnlocked[a][s] = true;
    }
    // Wrapping to the front. `a` when it is the only one.
    int nextOpenArea(int a) const;
    LadderStep nextStep(int a, int s) const;
    int titlesHeld() const;
};

// Per species, so the record outlives the pet and "three different species deep" is answerable.
struct SpeciesDive {
    const CreatureDef* def = nullptr;
    int depth = 0;
};

// Ever held, raised and taken deep. Nothing here is ever removed: spending an item does not
// un-collect it.
struct OperatorShelves {
    std::vector<const ItemDef*> collectedItems;
    std::vector<SpeciesDive> speciesDives;
    std::vector<const CreatureDef*> raisedCreatures;

    bool itemCollected(const char* id) const;
    bool collect(const ItemDef& d);   // true when it is the first of its kind
    bool creatureRaised(const char* id) const;
    int deepestDive(const char* creatureId) const;   // 0 = never dived
    int deepestDiveEver() const;
    // Held at some point, not held NOW: selling the chip cannot take the set back.
    bool themeUnlocked(int row) const;    // a kThemes row
    uint32_t themesUnlocked() const;      // one bit per row
    // True when it beat that species' standing record.
    bool recordDive(const CreatureDef* c, int depth);
};

// The Cant (core/model/cant.h) and the SHAKES that buy it, a captured handshake a sigil.
struct OperatorCant {
    SigilSet sigils = 0;
    int handshakesSeen = 0;   // handshake flags banked: captured (deduped by BSSID) or won
    int shakesSpent = 0;      // never above handshakesSeen
    std::vector<FlagLock> flagLocks;   // flags lost in a duel, at most kFlagLockCap

    bool flagLocked(uint64_t bssid, uint32_t nowMs) const;
    void lapseFlagLocks(uint32_t nowMs);   // drop the ones that have run out
    // At the cap, the one that expires soonest makes room.
    void lockFlag(uint64_t bssid, uint32_t forMs, uint32_t nowMs);

    int shakesUnspent() const { return handshakesSeen - shakesSpent; }
    // In a fixed order, so "four sigils" names the same four letters wherever they were learned.
    void learnNextSigil() { sigils = learnSigil(sigils); }
};

// The ARCH shelf. A rack pet is kept as Pet::stored wrote it, and Pet::thawed rebuilds it on
// Deploy. A record is what is left of a pet that died or was sold, and holds no slot.
struct OperatorArch {
    std::vector<SaveStoredPet> rack;
    std::vector<SaveRecord> records;
};

// Which quotes to draw from. The VAULT wants an unsolved one, or a solved one to re-run once there
// are none; the arcade cabinet only ever a solved one.
enum class QuotePick : uint8_t { Unsolved, Solved };

struct Operator {
    // --- Who they are on the 'net -----------------------------------------------
    char hackerTag[kHackerTagMax + 1] = "NETRUNNER_99";
    // Rank is stored beside the count it derives from, so a retune never demotes a save.
    int networksSeen = 0;
    int hackerRank = 0;
    // A kCrews row, or -1. The save stores the crew's id. A crew needs a home network, which
    // joinCrew and loading both enforce.
    int crewIndex = -1;
    uint64_t homeNetworkKey = 0;   // packed 48-bit BSSID, 0 = none
    bool hasHomeNetwork() const { return homeNetworkKey != 0; }
    char homeNetworkName[kSaveNetNameCap] = {0};
    int petsRaised = 0;            // eggs hatched
    uint32_t uptimeBase = 0;       // uptime banked by earlier boots (lifetimeUptimeMs)
    uint32_t lifetimeSteps = 0;    // explore steps, every pet and run

    // --- What they hold ----------------------------------------------------------
    int bits = kStartBits;
    bool canAfford(int cost) const { return bits >= cost; }
    // All of it or nothing.
    bool spend(int cost) {
        if (!canAfford(cost)) return false;
        bits -= cost;
        return true;
    }
    ModPool modPool = ModPool::starting();   // the spares no pet has installed
    RigAccount rig;

    OperatorTallies tallies;
    OperatorReveals reveals;
    OperatorWorld world;
    OperatorShelves shelves;
    OperatorCant cant;
    OperatorArch arch;
    // None is AUTO. Owning one is derived (Game::backgroundOwned).
    SceneId backgroundPick = SceneId::None;
    // AUTO: at a sub-area's win target the walk fights its boss and moves on by itself. Off, it
    // farms where it was armed.
    bool autoProgress = true;
    // SINKHOLES: a held encounter bypass is spent on each wild met. Off, the walk fights and keeps
    // them.
    bool useEncounterBypass = true;
    GearLoadout gear[kEndlessZoneCount];

    // In every mode a quote's own gate comes first: the arcade may not replay one never earned.
    bool quoteOffered(int quoteIndex, QuotePick pick) const;
    // Without one, a cashed Decryptogram replays a solved quote for Bits only.
    bool quotesLeftToWin() const;
    // The lines a new egg may be laid from (EggLineDef::gatedBy).
    std::vector<const EggLineDef*> eggLines(const ContentRegistry& reg) const;

    // At game-ms `nowMs`. A spare mod the running content no longer defines is dropped.
    SaveOperator saved(const ContentRegistry& reg, uint32_t nowMs) const;
    // Ids the running content no longer defines are dropped. A record keeps its own, which the
    // shelf shows as "?".
    static Operator loaded(const SaveOperator& s,
                           const ContentRegistry& reg);
};

}  // namespace mal
