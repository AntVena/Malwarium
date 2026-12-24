#include "core/app/operator.h"

#include <algorithm>
#include <cstring>

#include "core/content/content_backgrounds.h"
#include "core/content/content_crews.h"
#include "core/content/content_recipes.h"  // kMergeRecipes
#include "core/content/content_tables.h"   // kModWireCap
#include "core/content/defs.h"
#include "core/content/registry.h"

namespace mal {

namespace {

SaveId saveId(const char* id) {
    SaveId s;
    if (id) std::strncpy(s.id, id, kSaveIdCap - 1);
    return s;
}

// Copy what overlaps of a length-prefixed set and leave the rest zero. A shorter set is
// an older save, and a longer one a build with a bigger catalogue: the bits this build
// can name come back, and the rest return on the build that has them.
template <typename Def>
void saveIds(std::vector<SaveId>& out, const std::vector<const Def*>& defs) {
    out.reserve(defs.size());
    for (const Def* def : defs) out.push_back(saveId(def->id));
}

void saveDivePick(const DivePick& p, uint8_t& kind, SaveId& item) {
    kind = static_cast<uint8_t>(p.kind);
    item = saveId(p.kind == DivePickKind::Item && p.item ? p.item->id : nullptr);
}
void saveDiveLoadout(const DiveLoadout& d, SaveOperator& s) {
    s.diveAutoRedive = d.autoRedive ? 1 : 0;
    saveDivePick(d.bell, s.diveBellKind, s.diveBellItem);
    saveDivePick(d.device, s.diveDeviceKind, s.diveDeviceItem);
}

DivePick loadedDivePick(uint8_t kind, const SaveId& item, const ContentRegistry& reg) {
    DivePick p;
    if (kind == static_cast<uint8_t>(DivePickKind::Best)) {
        p.kind = DivePickKind::Best;
    } else if (kind == static_cast<uint8_t>(DivePickKind::Item)) {
        if (const ItemDef* d = reg.item(item.id)) { p.kind = DivePickKind::Item; p.item = d; }
    }
    return p;
}
DiveLoadout loadedDiveLoadout(const SaveOperator& s, const ContentRegistry& reg) {
    DiveLoadout d;
    d.autoRedive = s.diveAutoRedive != 0;
    d.bell = loadedDivePick(s.diveBellKind, s.diveBellItem, reg);
    d.device = loadedDivePick(s.diveDeviceKind, s.diveDeviceItem, reg);
    return d;
}

// One byte per area for the v8 clears, and a bitmask byte per area (bit s = sub-area s)
// for the v13 sub-area flags. The v12 per-area boss byte is still written because the
// stream is version-layered, derived as "any sub-area boss unlocked" so it stays
// consistent with the flags that replaced it.
void saveWorld(const OperatorWorld& w, SaveOperator& s) {
    s.sectorCleared.assign(kAreaCount, 0);
    s.bossUnlocked.assign(kAreaCount, 0);
    s.subCleared.assign(kAreaCount, 0);
    s.subBossUnlocked.assign(kAreaCount, 0);
    for (int a = 0; a < kAreaCount; ++a) {
        s.sectorCleared[a] = w.sectorCleared[a] ? 1 : 0;
        for (int sub = 0; sub < kSubAreasPerArea; ++sub) {
            const uint8_t bit = static_cast<uint8_t>(1u << sub);
            if (w.subCleared[a][sub]) s.subCleared[a] |= bit;
            if (w.subBossUnlocked[a][sub]) {
                s.subBossUnlocked[a] |= bit;
                s.bossUnlocked[a] = 1;
            }
        }
    }
    s.titlesUnlocked = w.titlesUnlocked;
    s.equippedTitle = w.equippedTitle;
}

template <size_t N>
void loadBits(uint8_t (&out)[N], const std::vector<uint8_t>& in) {
    for (size_t i = 0; i < N; ++i) out[i] = i < in.size() ? in[i] : 0;
}

}  // namespace

bool RigAccount::toggleService(int row) {
    if (!serviceOwned(row)) return false;
    const uint32_t bit = 1u << static_cast<unsigned>(row);
    if (!kRigUpgrades[row].askable) {
        servicesOff ^= bit;
        return true;
    }
    // Three positions, stepped in the order the board reads them.
    switch (serviceMode(row)) {
        case ServiceMode::On:  servicesAsk |= bit; break;
        case ServiceMode::Ask: servicesAsk &= ~bit; servicesOff |= bit; break;
        case ServiceMode::Off: servicesOff &= ~bit; break;
    }
    return true;
}

bool RigAccount::recipeOwned(int recipeIndex) const {
    if (recipeIndex < 0 || recipeIndex >= kMergeRecipeCount) return false;
    const int wire = kMergeRecipes[recipeIndex].wire;
    if (wire < 0 || wire >= kMergeRecipeWireCap) return false;
    return (recipesOwned[wire / 8] & (1u << (wire % 8))) != 0;
}

bool RigAccount::grantRecipe(int recipeIndex) {
    if (recipeIndex < 0 || recipeIndex >= kMergeRecipeCount) return false;
    const int wire = kMergeRecipes[recipeIndex].wire;
    if (wire < 0 || wire >= kMergeRecipeWireCap || recipeOwned(recipeIndex)) return false;
    recipesOwned[wire / 8] |= static_cast<uint8_t>(1u << (wire % 8));
    return true;
}

CryptogramTier OperatorTallies::quoteTier(int quoteIndex) const {
    if (quoteIndex < 0 || quoteIndex >= quoteCount()) return CryptogramTier::Hard;
    const int wire = quotes()[quoteIndex].wire;
    if (wire < 0 || wire >= kQuoteWireCap) return CryptogramTier::Hard;
    return static_cast<CryptogramTier>((quoteStates[wire / 4] >> (2 * (wire % 4))) & 0x3);
}

void OperatorTallies::setQuoteTier(int quoteIndex, CryptogramTier t) {
    if (quoteIndex < 0 || quoteIndex >= quoteCount()) return;
    const int wire = quotes()[quoteIndex].wire;
    if (wire < 0 || wire >= kQuoteWireCap) return;
    const int shift = 2 * (wire % 4);
    uint8_t& cell = quoteStates[wire / 4];
    cell = static_cast<uint8_t>((cell & ~(0x3u << shift)) |
                                (static_cast<unsigned>(t) << shift));
}

int OperatorTallies::quotesSolved() const {
    int n = 0;
    for (int i = 0; i < quoteCount(); ++i)
        n += quoteTier(i) == CryptogramTier::Solved ? 1 : 0;
    return n;
}

int OperatorWorld::areasCleared() const {
    int n = 0;
    for (int a = 0; a < kAreaCount; ++a) n += areaCleared(a) ? 1 : 0;
    return n;
}

int OperatorWorld::subAreasCleared() const {
    int n = 0;
    for (int a = 0; a < kAreaCount; ++a)
        for (int s = 0; s < kSubAreasPerArea; ++s) n += subAreaCleared(a, s) ? 1 : 0;
    return n;
}

bool OperatorWorld::areaBossReady(int a) const {
    if (!areaOpen(a) || sectorCleared[a]) return false;
    for (int s = 0; s < kSubAreasPerArea; ++s)
        if (!subCleared[a][s]) return false;
    return true;
}

int OperatorWorld::nextOpenArea(int a) const {
    for (int i = 1; i <= kAreaCount; ++i)
        if (const int next = (a + i) % kAreaCount; areaOpen(next)) return next;
    return a;
}

// By position, finished or not: stopping at the frontier would strand a hands-off farm loop
// the moment the ladder was complete.
LadderStep OperatorWorld::nextStep(int a, int s) const {
    if (subBossReady(a, s) && !subAreaCleared(a, s)) return {LadderStep::To::SubBoss, a, s};
    if (s < kSubAreasPerArea - 1) return {LadderStep::To::Walk, a, s + 1};
    // Past the last sub-area comes the area's own gauntlet. An area joined midway still has
    // sub-areas unbeaten, so it wraps to the first and comes back round once they all are.
    if (areaBossReady(a) || areaCleared(a)) return {LadderStep::To::AreaBoss, a, s};
    return {LadderStep::To::Walk, a, 0};
}

int OperatorWorld::titlesHeld() const {
    int n = 0;
    for (int a = 0; a < kAreaCount; ++a) n += titleUnlocked(a) ? 1 : 0;
    return n;
}

bool OperatorCant::flagLocked(uint64_t bssid, uint32_t nowMs) const {
    for (const FlagLock& l : flagLocks)
        if (l.bssid == bssid && l.until.pending(nowMs)) return true;
    return false;
}

void OperatorCant::lapseFlagLocks(uint32_t nowMs) {
    flagLocks.erase(std::remove_if(flagLocks.begin(), flagLocks.end(),
                                   [&](const FlagLock& l) { return !l.until.pending(nowMs); }),
                    flagLocks.end());
}

void OperatorCant::lockFlag(uint64_t bssid, uint32_t forMs, uint32_t nowMs) {
    lapseFlagLocks(nowMs);
    flagLocks.erase(std::remove_if(flagLocks.begin(), flagLocks.end(),
                                   [&](const FlagLock& l) { return l.bssid == bssid; }),
                    flagLocks.end());
    if (flagLocks.size() >= static_cast<size_t>(kFlagLockCap))
        flagLocks.erase(std::min_element(flagLocks.begin(), flagLocks.end(),
                                         [&](const FlagLock& a, const FlagLock& b) {
                                             return a.until.leftMs(nowMs) < b.until.leftMs(nowMs);
                                         }));
    flagLocks.push_back({bssid, Deadline::in(nowMs, forMs)});
}

bool OperatorShelves::itemCollected(const char* id) const {
    if (!id) return false;
    for (const ItemDef* d : collectedItems)
        if (std::strcmp(d->id, id) == 0) return true;
    return false;
}

bool OperatorShelves::creatureRaised(const char* id) const {
    if (!id) return false;
    for (const CreatureDef* c : raisedCreatures)
        if (std::strcmp(c->id, id) == 0) return true;
    return false;
}

int OperatorShelves::deepestDive(const char* creatureId) const {
    if (!creatureId) return 0;
    for (const SpeciesDive& s : speciesDives)
        if (s.def && std::strcmp(s.def->id, creatureId) == 0) return s.depth;
    return 0;
}

int OperatorShelves::deepestDiveEver() const {
    int best = 0;
    for (const SpeciesDive& s : speciesDives)
        if (s.depth > best) best = s.depth;
    return best;
}

bool OperatorShelves::recordDive(const CreatureDef* c, int depth) {
    if (!c || depth <= 0) return false;
    for (SpeciesDive& s : speciesDives) {
        if (s.def != c) continue;
        if (depth <= s.depth) return false;
        s.depth = depth;
        return true;
    }
    speciesDives.push_back({c, depth});
    return true;
}

// Each collection is reserved to its exact count first, for the reason Game::captureSave
// gives.
SaveOperator Operator::saved(const ContentRegistry& reg, uint32_t nowMs) const {
    SaveOperator s;
    std::strncpy(s.hackerTag, hackerTag, kHackerTagMax);
    s.networksSeen = networksSeen;
    s.hackerRank = hackerRank;
    if (const CrewDef* c = crew(crewIndex)) std::strncpy(s.crewId, c->id, kSaveIdCap - 1);
    s.homeNetworkKey = homeNetworkKey;
    std::strncpy(s.homeNetworkName, homeNetworkName, kSaveNetNameCap - 1);
    s.petsRaised = petsRaised;
    s.lifetimeUptimeMs = uptimeBase + nowMs;
    s.lifetimeSteps = lifetimeSteps;

    s.bits = bits;
    for (const OwnedMod& m : modPool.owned())
        if (const ModDef* def = reg.mod(m.id))
            saveSetModCount(s.ownedModCounts, def->wire, m.count);

    // Rows below kRigRowExtBase predate the v32 tail and keep a named field each; every
    // row from there up rides rigLevelsExt by position.
    s.bwUpgradeCount = rig.level[kRigRowBandwidth];
    s.fragAmountTier = static_cast<uint8_t>(rig.level[kRigRowFragReduce]);
    s.fragTriggerTier = static_cast<uint8_t>(rig.level[kRigRowFragTrigger]);
    s.itemTabsUnlocked = rig.level[kRigRowItemTabs] ? 1 : 0;
    s.bulkOpenUnlocked = rig.level[kRigRowBulkOpen] ? 1 : 0;
    s.rackSlotUpgradeCount = rig.level[kRigRowRackSlot];
    s.scrapingClusterLevel = rig.level[kRigRowScraping];
    s.dataMiningLevel = rig.level[kRigRowDataMining];
    s.mergeHubUnlocked = rig.level[kRigRowMergeHub] ? 1 : 0;
    s.rigLevelsExt.reserve(kRigUpgradeCount - kRigRowExtBase);
    for (int i = kRigRowExtBase; i < kRigUpgradeCount; ++i)
        s.rigLevelsExt.push_back(static_cast<uint16_t>(rig.level[i]));
    s.rigServicesOff = rig.servicesOff;
    s.rigServicesAsk = rig.servicesAsk;
    // The whole recipe set goes out as the v51 bitset, and its first four bytes also as
    // the v31 u32, which is all a reader older than the bitset can hold.
    s.recipeOwned.assign(rig.recipesOwned, rig.recipesOwned + kMergeRecipeWireBytes);
    s.recipesUnlocked = 0;
    for (int i = 0; i < 4; ++i)
        s.recipesUnlocked |= static_cast<uint32_t>(rig.recipesOwned[i]) << (i * 8);

    s.seenCreatures.reserve(reveals.seenCreatures.size());
    for (const CreatureDef* c : reveals.seenCreatures)
        s.seenCreatures.push_back(saveId(c->id));
    s.malbeastSeen = reveals.malbeastSeenMask;
    s.malbeastDefeated = reveals.malbeastDefeatedMask;
    // The bitsets go out at their full in-memory width, so a catalogue that grows into
    // spare capacity needs no save change.
    s.achievementEarned.assign(reveals.achEarned, reveals.achEarned + kAchBytes);
    s.achievementNotified.assign(reveals.achNotified, reveals.achNotified + kAchBytes);
    s.storyRead.assign(reveals.storyRead, reveals.storyRead + sizeof(reveals.storyRead));
    s.tipsSeen.assign(reveals.tipsSeen, reveals.tipsSeen + sizeof(reveals.tipsSeen));

    s.bossWins = tallies.bossWins;
    s.stackerWins = tallies.stackerWins;
    s.tourneyWins = tallies.tourneyWins;
    s.pvpWins = tallies.pvpWins;
    s.mergesCooked = tallies.mergesCooked;
    s.flagsTaken = tallies.flagsTaken;
    s.flagsDefended = tallies.flagsDefended;
    s.flagsHeld = tallies.flagsHeld;
    // One row per cabinet that has been played, id-keyed: the save carries history, not
    // the roster.
    for (int i = 0; i < arcadeGameCount() && i < kArcadeMaxCabinets; ++i) {
        if (tallies.arcadePlays[i] == 0) continue;
        s.arcadeIds.push_back(saveId(arcadeGames()[i].id));
        s.arcadePlays.push_back(tallies.arcadePlays[i]);
        s.arcadeWins.push_back(tallies.arcadeWins[i]);
        s.arcadeBest.push_back(tallies.arcadeBest[i]);
    }
    s.quoteStates.assign(tallies.quoteStates, tallies.quoteStates + kQuoteStateBytes);

    // AUTO writes 0, which is also what a pick with no row writes, since AUTO is the safe
    // reading.
    if (const BackgroundDef* b = backgroundFor(backgroundPick)) s.backgroundPick = b->wire;
    s.autoProgress = autoProgress ? 1 : 0;
    s.useEncounterBypass = useEncounterBypass ? 1 : 0;
    saveDiveLoadout(dive, s);

    saveWorld(world, s);
    saveIds(s.collectedItems, shelves.collectedItems);
    s.speciesDiveIds.reserve(shelves.speciesDives.size());
    s.speciesDiveDepths.reserve(shelves.speciesDives.size());
    for (const SpeciesDive& d : shelves.speciesDives) {
        if (!d.def) continue;
        s.speciesDiveIds.push_back(saveId(d.def->id));
        s.speciesDiveDepths.push_back(d.depth);
    }
    saveIds(s.raisedCreatures, shelves.raisedCreatures);
    s.cantSigils = cant.sigils;
    s.handshakesSeen = cant.handshakesSeen;
    s.shakesSpent = cant.shakesSpent;
    for (const FlagLock& l : cant.flagLocks) s.flagLocks.push_back({l.bssid, l.until.saved()});
    s.rack = arch.rack;
    s.records = arch.records;
    return s;
}

namespace {

// The spare pool. A v45+ save keeps a count per mod wire; its counts were capped when
// written, so each is its own ceiling here (modStorageCap would take copies from a player
// whose MOD STORAGE purchase was lost). An older save keeps one id per copy and is tallied
// up to the base cap, which is right because no migrating save owns MOD STORAGE. A pre-v17
// one still listed the installed mods among the spares, so those are skipped.
ModPool loadedModPool(const SaveOperator& s, const SaveId (&activeMods)[kModSlots],
                      const ContentRegistry& reg) {
    ModPool pool;
    if (s.hasModCountData) {
        for (int wire = 0; wire < kModWireCap; ++wire) {
            const int n = saveModCount(s.ownedModCounts, wire);
            if (n <= 0) continue;
            const ModDef* def = reg.modByWire(wire);
            if (!def) continue;
            for (int i = 0; i < n; ++i) pool.grant(def->id, n);
        }
        return pool;
    }
    for (const SaveId& m : s.ownedMods) {
        const ModDef* def = reg.mod(m.id);
        if (!def) continue;
        if (!s.hasPermanentModData) {
            bool inSlot = false;
            for (const SaveId& e : activeMods)
                if (std::strcmp(e.id, m.id) == 0) { inSlot = true; break; }
            if (inSlot) continue;
        }
        pool.grant(def->id, kModCopyCapBase);   // surplus copies simply don't fit
    }
    return pool;
}

RigAccount loadedRig(const SaveOperator& s) {
    RigAccount r;
    r.level[kRigRowBandwidth] = s.bwUpgradeCount < 0 ? 0 : s.bwUpgradeCount;
    r.level[kRigRowFragReduce] = s.fragAmountTier;
    r.level[kRigRowFragTrigger] = s.fragTriggerTier;
    r.level[kRigRowItemTabs] = s.itemTabsUnlocked ? 1 : 0;
    r.level[kRigRowBulkOpen] = s.bulkOpenUnlocked ? 1 : 0;
    r.level[kRigRowRackSlot] = s.rackSlotUpgradeCount < 0 ? 0 : s.rackSlotUpgradeCount;
    r.level[kRigRowScraping] = s.scrapingClusterLevel < 0 ? 0 : s.scrapingClusterLevel;
    r.level[kRigRowDataMining] = s.dataMiningLevel < 0 ? 0 : s.dataMiningLevel;
    r.level[kRigRowMergeHub] = s.mergeHubUnlocked ? 1 : 0;
    for (int i = kRigRowExtBase; i < kRigUpgradeCount; ++i) {
        const size_t idx = static_cast<size_t>(i - kRigRowExtBase);
        r.level[i] = idx < s.rigLevelsExt.size() ? s.rigLevelsExt[idx] : 0;
    }
    r.servicesOff = s.rigServicesOff;
    r.servicesAsk = s.rigServicesAsk;
    // The bitset is authoritative: save.cpp seeds it from the v31 u32 for a blob older
    // than v51, so this reads one field however old the save is.
    loadBits(r.recipesOwned, s.recipeOwned);
    return r;
}

OperatorReveals loadedReveals(const SaveOperator& s, const ContentRegistry& reg) {
    OperatorReveals v;
    // Deduplicated because a rename row can retire two ids onto one successor
    // (save.h's renamedIds), and these lists are tallies.
    for (const SaveId& id : s.seenCreatures)
        if (const CreatureDef* c = reg.creature(id.id)) {
            bool have = false;
            for (const CreatureDef* seen : v.seenCreatures) have = have || seen == c;
            if (!have) v.seenCreatures.push_back(c);
        }
    v.malbeastSeenMask = s.malbeastSeen;
    v.malbeastDefeatedMask = s.malbeastDefeated;
    loadBits(v.achEarned, s.achievementEarned);
    loadBits(v.achNotified, s.achievementNotified);
    if (s.achievementEarned.empty() && s.achievementsMask != 0) {
        // Pre-v40: the legacy u32, whose bit i is wire number i. `notified` stays clear,
        // so an upgraded device announces everything it has earned.
        for (int i = 0; i < 4 && i < kAchBytes; ++i)
            v.achEarned[i] = static_cast<uint8_t>((s.achievementsMask >> (8 * i)) & 0xFF);
    }
    loadBits(v.storyRead, s.storyRead);
    loadBits(v.tipsSeen, s.tipsSeen);
    // A v66+ save always writes the tips at full width, so an empty set is an older
    // device already in use: its operator has opened the menu, played the Ransomware
    // hatch every device starts on, cared for a pet and walked it. A line it has never
    // laid still gets its briefing.
    if (s.tipsSeen.empty())
        for (Tip t : {Tip::MenuOpened, Tip::HatchDecrypt, Tip::CareFed, Tip::CareFrag,
                      Tip::CareHappy, Tip::FirstWalk, Tip::FirstError, Tip::NearTheLine,
                      Tip::FirstCache})
            v.setTipSeen(t);
    return v;
}

OperatorTallies loadedTallies(const SaveOperator& s) {
    OperatorTallies t;
    t.bossWins = s.bossWins;
    t.stackerWins = s.stackerWins;
    t.tourneyWins = s.tourneyWins;
    t.pvpWins = s.pvpWins;
    t.mergesCooked = s.mergesCooked;
    t.flagsTaken = s.flagsTaken;
    t.flagsDefended = s.flagsDefended;
    t.flagsHeld = s.flagsHeld;
    // A row naming a cabinet this build no longer has lands nowhere. A short list (an
    // older save, or one from a build with fewer cabinets) reads 0.
    for (size_t i = 0; i < s.arcadeIds.size(); ++i) {
        const int row = arcadeGameIndexById(s.arcadeIds[i].id);
        if (row < 0 || row >= kArcadeMaxCabinets) continue;
        t.arcadePlays[row] = i < s.arcadePlays.size() ? s.arcadePlays[i] : 0;
        t.arcadeWins[row] = i < s.arcadeWins.size() ? s.arcadeWins[i] : 0;
        t.arcadeBest[row] = i < s.arcadeBest.size() ? s.arcadeBest[i] : 0;
    }
    loadBits(t.quoteStates, s.quoteStates);
    return t;
}

// Extra entries from a build with more areas are ignored, and a short list reads as not
// cleared. A pre-v13 blob has no sub-area flags: a cleared area had every sub-area
// beaten, so all five read as cleared and unlocked. Its v12 per-area boss byte names no
// sub-area, so an unlock in flight is dropped rather than credited to the wrong one.
OperatorWorld loadedWorld(const SaveOperator& s) {
    OperatorWorld w;
    const auto at = [](const std::vector<uint8_t>& v, int i) -> uint8_t {
        return i < static_cast<int>(v.size()) ? v[i] : 0;
    };
    const bool haveSub = !s.subCleared.empty() || !s.subBossUnlocked.empty();
    for (int a = 0; a < kAreaCount; ++a) {
        w.sectorCleared[a] = at(s.sectorCleared, a) != 0;
        for (int sub = 0; sub < kSubAreasPerArea; ++sub) {
            const uint8_t bit = static_cast<uint8_t>(1u << sub);
            w.subCleared[a][sub] = haveSub ? (at(s.subCleared, a) & bit) != 0
                                           : w.sectorCleared[a];
            w.subBossUnlocked[a][sub] = haveSub ? (at(s.subBossUnlocked, a) & bit) != 0
                                                : w.sectorCleared[a];
        }
    }
    // Bits past the live area count, and an equip naming a Title that is not unlocked,
    // would make the CFG picker show a Title nobody earned.
    w.titlesUnlocked = s.titlesUnlocked & ((1u << kAreaCount) - 1u);
    w.equippedTitle = w.titleUnlocked(s.equippedTitle) ? s.equippedTitle : -1;
    return w;
}

// Pre-v40 nothing counted boss rounds, but the clear flags prove a floor: every cleared
// sub-area and area had its boss beaten at least once. Seeding from them spares an
// established device re-beating finished content for the early rungs, and can only
// undercount.
int seededBossWins(const OperatorWorld& w) {
    int n = 0;
    for (int a = 0; a < kAreaCount; ++a) {
        if (w.sectorCleared[a]) ++n;
        for (int sub = 0; sub < kSubAreasPerArea; ++sub)
            if (w.subCleared[a][sub]) ++n;
    }
    return n;
}

// Deduplicated for the reason loadedReveals gives. The rack and records are not folded
// into the raised species here: Game does that through markCreatureRaised, which also
// announces a background the blob's tally missed.
OperatorShelves loadedShelves(const SaveOperator& s, const ContentRegistry& reg) {
    OperatorShelves v;
    for (const SaveId& id : s.collectedItems)
        if (const ItemDef* it = reg.item(id.id)) v.collectedItems.push_back(it);
    for (size_t i = 0; i < s.speciesDiveIds.size(); ++i) {
        const int depth = i < s.speciesDiveDepths.size() ? s.speciesDiveDepths[i] : 0;
        if (const CreatureDef* c = reg.creature(s.speciesDiveIds[i].id))
            v.speciesDives.push_back({c, depth});
    }
    for (const SaveId& id : s.raisedCreatures)
        if (const CreatureDef* c = reg.creature(id.id))
            if (!v.creatureRaised(c->id)) v.raisedCreatures.push_back(c);
    return v;
}

// A blob claiming more spent than were ever captured reads back as an empty purse, so
// the next save writes the corrected figure.
OperatorCant loadedCant(const SaveOperator& s) {
    OperatorCant c;
    c.sigils = s.cantSigils;
    c.handshakesSeen = s.handshakesSeen;
    c.shakesSpent = s.shakesSpent < 0 ? 0
                  : (s.shakesSpent > s.handshakesSeen ? s.handshakesSeen : s.shakesSpent);
    for (const SaveFlagLock& l : s.flagLocks) {
        if (c.flagLocks.size() >= static_cast<size_t>(kFlagLockCap)) break;
        if (l.bssid) c.flagLocks.push_back({l.bssid, Deadline::loaded(l.untilMs)});
    }
    return c;
}

// A rack pet whose species the running content no longer defines cannot be deployed.
OperatorArch loadedArch(const SaveOperator& s, const ContentRegistry& reg) {
    OperatorArch v;
    for (const SaveStoredPet& p : s.rack)
        if (reg.creature(p.id)) v.rack.push_back(p);
    v.records = s.records;
    return v;
}

}  // namespace

Operator Operator::loaded(const SaveOperator& s, const SaveId (&activeMods)[kModSlots],
                          const ContentRegistry& reg) {
    Operator o;
    std::strncpy(o.hackerTag, s.hackerTag, sizeof(o.hackerTag) - 1);
    o.hackerTag[sizeof(o.hackerTag) - 1] = '\0';
    o.networksSeen = s.networksSeen;
    o.hackerRank = s.hackerRank;
    // A crew that no longer exists loads as none rather than as whatever now holds its
    // row, and no save loads into a crew without a home network.
    o.homeNetworkKey = s.homeNetworkKey;
    std::strncpy(o.homeNetworkName, s.homeNetworkName, sizeof(o.homeNetworkName) - 1);
    o.homeNetworkName[sizeof(o.homeNetworkName) - 1] = '\0';
    o.crewIndex = o.homeNetworkKey != 0 ? crewIndexById(s.crewId) : -1;
    o.petsRaised = s.petsRaised;
    o.uptimeBase = s.lifetimeUptimeMs;
    o.lifetimeSteps = s.lifetimeSteps;

    o.bits = s.bits;
    o.modPool = loadedModPool(s, activeMods, reg);
    o.rig = loadedRig(s);
    o.reveals = loadedReveals(s, reg);
    o.tallies = loadedTallies(s);
    o.world = loadedWorld(s);
    if (o.tallies.bossWins == 0) o.tallies.bossWins = seededBossWins(o.world);
    o.shelves = loadedShelves(s, reg);
    o.cant = loadedCant(s);
    o.arch = loadedArch(s, reg);
    // Ownership is the game's to check (Game::restoreBackgroundPick); a wire from a newer
    // build has no row here and reads as AUTO.
    const BackgroundDef* b = backgroundByWire(s.backgroundPick);
    o.backgroundPick = b ? b->scene : SceneId::None;
    o.autoProgress = s.autoProgress != 0;
    o.useEncounterBypass = s.useEncounterBypass != 0;
    o.dive = loadedDiveLoadout(s, reg);
    return o;
}

}  // namespace mal
