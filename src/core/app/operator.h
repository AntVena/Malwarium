// operator.h: the Operator record (CONTRIBUTING, "Where state lives"). The player, across
// every pet: who they are on the 'net, their wallet and spare mods, the Rig Shop account,
// what they have earned, played and been shown, how far up the EXPL ladder they are, the
// Cant, and the ARCH shelf of stored pets and records. Game holds it as Player::op and reads
// it through Game::operatorRecord().
//
// Every part lasts until a WIPE EVERYTHING factory reset, which replaces the whole record
// (Game::wipeDeviceProgress). Operator::saved and Operator::loaded (operator_save.cpp) are its
// only mapping to the save.
//
// It sits in app/ rather than model/ because the Rig Shop table its queries read
// (game_rig_shop.h) is an app-layer header.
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
struct ItemDef;

// The one-time onboarding tips: the briefing in front of each egg line's hatch game, and
// the idle nudge that says which button opens the menu. A Tip's value is its bit in
// OperatorReveals::tipsSeen: append, never renumber or reuse.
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

// Floored at +1 while there is a bonus: a small value at a low percentage would otherwise
// truncate to nothing and make the purchase look inert.
inline int applyBonusPct(int value, int pct) {
    if (pct <= 0 || value <= 0) return value;
    return value + std::max(1, value * pct / 100);
}

// Everything bought on the Rig Shop, and the switches over its SERVICES. A row's level
// is its purchase count, or 0/1 for a one-time unlock; rows are indexed by RigRow.
struct RigAccount {
    int level[kMaxRigUpgrades] = {};
    // The OFF half is stored, and the ASK half, so that zero reads as what a save from
    // before either switch existed means: every bought service running, at YES.
    static_assert(kMaxRigUpgrades <= 32, "servicesOff is one bit per rig row");
    uint32_t servicesOff = 0;   // set = an owned service switched off
    uint32_t servicesAsk = 0;   // set = an askable service at ASK; read while not off
    // The Merge Hub's known recipes, one bit per MergeRecipe::wire, read and written only
    // through the pair below. Never bought: the Decryptogram's prize ladder is the only
    // writer. Kept beside the Hub's row because the save writes both in one section.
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

    // Anything left to buy on `row`. The SHOP's A-cycle, its render loop and
    // Game::buyRigUpgrade all defer to it, so the list can't show a row the cursor skips.
    bool offered(int row) const {
        return row >= 0 && row < kRigUpgradeCount &&
               level[row] < kRigUpgrades[row].maxLevel;
    }
    // Price of the next purchase on `row`, from the row's own curve (game_rig_shop.h).
    int costFor(int row) const {
        const RigUpgradeDef& d = kRigUpgrades[row];
        return rigUpgradeCost(d.costStart, level[row], d.curve, d.costStep);
    }

    // A SERVICE is a row that acts between events without being asked (the two backup
    // auto-arms, Disk Maintenance's auto-defrag). Owning one is a purchase; running it is
    // a switch, because a service spends the player's Bits or a decision they might want
    // back, so every effect site asks featureActive, never the level.
    bool serviceOwned(int row) const {
        return row >= 0 && row < kRigUpgradeCount && kRigUpgrades[row].service &&
               level[row] > 0;
    }
    // Is `row`'s effect live: owned, and not switched off? A row that is not a service has
    // no switch, so owning it is the whole answer. An askable service at ASK counts as
    // live: it runs and hands the decision back, and serviceMode says which.
    bool featureActive(int row) const {
        if (row < 0 || row >= kRigUpgradeCount || level[row] <= 0) return false;
        if (!kRigUpgrades[row].service) return true;
        return (servicesOff & (1u << row)) == 0;
    }
    ServiceMode serviceMode(int row) const {
        if (!featureActive(row)) return ServiceMode::Off;
        if (kRigUpgrades[row].askable && (servicesAsk & (1u << row)) != 0)
            return ServiceMode::Ask;
        return ServiceMode::On;
    }
    // The word the SERVICES board prints for a row's switch: ON/OFF for a two-way service,
    // YES/ASK/NO for an askable one, whose question is "use them for me?".
    const char* serviceWord(int row) const {
        const ServiceMode m = serviceMode(row);
        if (!kRigUpgrades[row].askable) return m == ServiceMode::Off ? "OFF" : "ON";
        return m == ServiceMode::On ? "YES" : m == ServiceMode::Ask ? "ASK" : "NO";
    }
    // The owned services in table order, which is what the SERVICES board lists. Returns
    // how many were written.
    int serviceRows(int (&out)[kRigUpgradeCount]) const {
        int n = 0;
        for (int i = 0; i < kRigUpgradeCount; ++i)
            if (serviceOwned(i)) out[n++] = i;
        return n;
    }
    // The SHOP carries its SERVICES head slot only once there is a service to switch, so
    // the head slot never opens an empty board.
    bool servicesOffered() const {
        for (int i = 0; i < kRigUpgradeCount; ++i)
            if (serviceOwned(i)) return true;
        return false;
    }
    // Owned services that are running: the head slot's "2/3 ON".
    int servicesRunning() const {
        int n = 0;
        for (int i = 0; i < kRigUpgradeCount; ++i)
            if (serviceOwned(i) && featureActive(i)) ++n;
        return n;
    }
    // Step an owned service's switch: On/Off, or YES -> ASK -> NO -> YES on an askable
    // one. False, and nothing stored, on a row that is not an owned service.
    bool toggleService(int row);
};

// The lifetime counts the countable achievements measure, and the arcade's and the
// Decryptogram's standing.
struct OperatorTallies {
    int bossWins = 0;       // boss rounds won; a gauntlet round counts as one
    // Stacker boards cleared by hand in MAINT. The operator's, since it measures skill
    // rather than whichever pet was on the shelf.
    int stackerWins = 0;
    int tourneyWins = 0;    // ROCK THE DOCK brackets taken
    int pvpWins = 0;        // LINK duels won, counted at the verdict
    int mergesCooked = 0;   // dishes cooked at the MERGE HUB
    int flagsTaken = 0;     // handshake flags won off their holder
    int flagsDefended = 0;  // flags kept through a duel
    int flagsHeld = 0;      // flags held for their whole window
    // Per GAMES roster row (content_arcade.h's index order).
    int arcadePlays[kArcadeMaxCabinets] = {0};
    int arcadeWins[kArcadeMaxCabinets] = {0};
    int arcadeBest[kArcadeMaxCabinets] = {0};   // high score
    // How each quote stands, two bits per QuoteDef::wire, four to a byte, read
    // and written only through the pair below. Out-of-range, and any row whose wire is
    // past kQuoteWireCap, reads Hard, never played.
    uint8_t quoteStates[kQuoteStateBytes] = {0};
    CryptogramTier quoteTier(int quoteIndex) const;   // by quotes() row
    void setQuoteTier(int quoteIndex, CryptogramTier t);
    int quotesSolved() const;
};

// What the operator has been shown or has earned, as the 'Pedia, the achievements, the
// STORY and the tips read it.
struct OperatorReveals {
    // Creatures faced in combat but never raised: stable registry pointers.
    std::vector<const CreatureDef*> seenCreatures;
    // Which of the wild-malbeast roster, by row (wild_roster.h's wildMalbeastId).
    WireSet<kWildMalbeastCap> malbeastsSeen;
    WireSet<kWildMalbeastCap> malbeastsDefeated;
    // Indexed by AchievementDef::wire, never by table position, so the catalogue can be
    // regrouped and still load an old save. `notified` is kept apart so an update that
    // retro-awards a back catalogue announces every row instead of absorbing them.
    WireSet<kAchievementWireCap> achEarned;
    WireSet<kAchievementWireCap> achNotified;
    // One bit per StoryChapterDef::wire, so a chapter fires once on this device however
    // many pets walk past its beat.
    WireSet<kStoryWireCap> storyRead;
    WireSet<kTipWireCap> tipsSeen;      // one bit per Tip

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
    // A 10-win streak opened the sub-area's manual boss trigger. The streak itself is
    // run state and not kept.
    bool subBossUnlocked[kAreaCount][kSubAreasPerArea] = {};
    uint32_t titlesUnlocked = 0;   // bit i = area i's Title
    int equippedTitle = -1;        // the shown Title's area, or -1 for none

    bool areaCleared(int a) const { return a >= 0 && a < kAreaCount && sectorCleared[a]; }
    bool subAreaCleared(int a, int s) const {
        return a >= 0 && a < kAreaCount && s >= 0 && s < kSubAreasPerArea && subCleared[a][s];
    }
    bool subBossReady(int a, int s) const {
        return a >= 0 && a < kAreaCount && s >= 0 && s < kSubAreasPerArea &&
               subBossUnlocked[a][s];
    }
    bool titleUnlocked(int a) const {
        return a >= 0 && a < kAreaCount && (titlesUnlocked & (1u << a)) != 0;
    }
    int areasCleared() const;
    int subAreasCleared() const;

    bool areaOpen(int a) const { return ladderAreaOpen(a, sectorCleared); }
    bool zoneOpen(int zone) const {   // an index into kEndlessZones
        return zone >= 0 && zone < kEndlessZoneCount &&
               ladderZoneOpen(*kEndlessZones[zone], sectorCleared);
    }
    // Every sub-area of an open area cleared, and the area itself not yet.
    bool areaBossReady(int a) const;
    // The streak was met on a sub-area. One already cleared never re-arms its boss.
    void openSubBoss(int a, int s) {
        if (a >= 0 && a < kAreaCount && s >= 0 && s < kSubAreasPerArea && !subCleared[a][s])
            subBossUnlocked[a][s] = true;
    }
    // The next open area after `a`, wrapping to the front; `a` when it is the only one.
    int nextOpenArea(int a) const;
    LadderStep nextStep(int a, int s) const;
    int titlesHeld() const;
};

// One species' deepest DeepWeb Dive. Kept per species rather than as one device
// high-water mark, so the record outlives the pet that set it, "take three different
// species deep" is answerable, and a line's record is the max over its members.
struct SpeciesDive {
    const CreatureDef* def = nullptr;
    int depth = 0;
};

// What the operator has ever held, raised and taken deep. Borrowed registry pointers,
// like OperatorReveals::seenCreatures. Nothing here is ever removed: spending an item
// does not un-collect it, and a species evolved past stays raised.
struct OperatorShelves {
    std::vector<const ItemDef*> collectedItems;
    std::vector<SpeciesDive> speciesDives;
    std::vector<const CreatureDef*> raisedCreatures;

    bool itemCollected(const char* id) const;
    bool collect(const ItemDef& d);   // true when it is the first of its kind
    bool creatureRaised(const char* id) const;
    int deepestDive(const char* creatureId) const;   // 0 = never dived
    int deepestDiveEver() const;
    // Record `depth` against `c` if it beats that species' standing record. True when
    // the shelf changed.
    bool recordDive(const CreatureDef* c, int depth);
};

// The Cant (core/model/cant.h) and the SHAKES that buy it. A sigil costs a captured
// handshake, so the learned set, the lifetime capture count and what has been paid out
// of it are the whole of what the guardian ladder remembers. Unspent is derived.
struct OperatorCant {
    SigilSet sigils = 0;
    int handshakesSeen = 0;   // handshake flags banked: captured (deduped by BSSID) or won
    int shakesSpent = 0;      // never above handshakesSeen
    std::vector<FlagLock> flagLocks;   // flags lost in a duel, at most kFlagLockCap

    bool flagLocked(uint64_t bssid, uint32_t nowMs) const;
    void lapseFlagLocks(uint32_t nowMs);   // drop the ones that have run out
    // Lock `bssid` for `forMs`, dropping expired locks first and then, at the cap, the one
    // that expires soonest.
    void lockFlag(uint64_t bssid, uint32_t forMs, uint32_t nowMs);

    int shakesUnspent() const {
        const int n = handshakesSeen - shakesSpent;
        return n > 0 ? n : 0;
    }
    // The next letter in the fixed reveal order (learnSigil), so "four sigils" names the
    // same four letters wherever they were learned.
    void learnNextSigil() { sigils = learnSigil(sigils); }
};

// The ARCH shelf. A rack pet is kept as Pet::stored wrote it: it does not change while
// stored, nothing reads it but the shelf's rows, and Pet::thawed rebuilds it on Deploy.
// A record is the lasting trace of a pet that died or was sold, and holds no slot.
struct OperatorArch {
    std::vector<SaveStoredPet> rack;
    std::vector<SaveRecord> records;
};

struct Operator {
    // --- Who they are on the 'net -----------------------------------------------
    char hackerTag[kHackerTagMax + 1] = "NETRUNNER_99";
    // Rank is stored beside the count it derives from, so a threshold retune never
    // demotes a save. The per-network history is the SD-backed NetworkLedger.
    int networksSeen = 0;
    int hackerRank = 0;
    // A crew needs a home network: joinCrew refuses without one, and loading re-applies
    // that. crewIndex is a kCrews row, -1 = none; the save stores the crew's id.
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
    // Pay `cost`, or nothing when there is not enough.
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
    // The chosen habitat background, SceneId::None for AUTO. Owning one is derived
    // (Game::backgroundOwned), so only the pick is kept.
    SceneId backgroundPick = SceneId::None;
    // AUTO on the explore walk: after a sub-area's win target the walk fights its boss and
    // moves on by itself (Game::autoProgressStep); off, it farms where it was armed. How
    // this player likes to walk, whichever pet is doing it, so it outlives every walk.
    bool autoProgress = true;
    // SINKHOLES on the explore walk: on, a held encounter bypass is spent on each wild
    // the walk meets (Game::startEncounter); off, the walk fights and keeps the traps. How
    // this player likes to walk, so it outlives every walk like AUTO above.
    bool useEncounterBypass = true;
    GearLoadout gear[kEndlessZoneCount];

    // This record as the save keeps it, at game-ms `nowMs`. A spare mod the running
    // content no longer defines has no wire to write to and is dropped.
    SaveOperator saved(const ContentRegistry& reg, uint32_t nowMs) const;
    // The record a save holds. Ids the running content no longer defines are dropped (a
    // record keeps its id, since the shelf resolves an unknown one to "?").
    static Operator loaded(const SaveOperator& s,
                           const ContentRegistry& reg);
};

}  // namespace mal
