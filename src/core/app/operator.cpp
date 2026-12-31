#include "core/app/operator.h"

#include <algorithm>
#include <cstring>

#include "core/is_index.h"
#include "core/content/content_recipes.h"  // kMergeRecipes
#include "core/content/content_themes.h"
#include "core/content/defs.h"
#include "core/content/registry.h"

namespace mal {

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
    if (!isIndex(recipeIndex, kMergeRecipeCount)) return false;
    return recipesOwned.has(kMergeRecipes[recipeIndex].wire);
}

bool RigAccount::grantRecipe(int recipeIndex) {
    if (!isIndex(recipeIndex, kMergeRecipeCount)) return false;
    const int wire = kMergeRecipes[recipeIndex].wire;
    if (!isIndex(wire, kMergeRecipeWireCap) || recipeOwned(recipeIndex)) return false;
    recipesOwned.add(wire);
    return true;
}

CryptogramTier OperatorTallies::quoteTier(int quoteIndex) const {
    if (!isIndex(quoteIndex, quoteCount())) return CryptogramTier::Hard;
    const int wire = quotes()[quoteIndex].wire;
    if (!isIndex(wire, kQuoteWireCap)) return CryptogramTier::Hard;
    return static_cast<CryptogramTier>((quoteStates[wire / 4] >> (2 * (wire % 4))) & 0x3);
}

void OperatorTallies::setQuoteTier(int quoteIndex, CryptogramTier t) {
    if (!isIndex(quoteIndex, quoteCount())) return;
    const int wire = quotes()[quoteIndex].wire;
    if (!isIndex(wire, kQuoteWireCap)) return;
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

bool OperatorTallies::cabinetOffered(int row) const {
    switch (arcadeGames()[row].unlock) {
        case ArcadeUnlock::Always: break;
        case ArcadeUnlock::QuotesSolved: return quotesSolved() >= kQuoteArcadeUnlockWins;
    }
    return true;
}

int OperatorTallies::cabinetsOffered(int (&out)[kArcadeMaxCabinets]) const {
    int n = 0;
    for (int i = 0; i < arcadeGameCount(); ++i)
        if (cabinetOffered(i)) out[n++] = i;
    return n;
}

void OperatorTallies::moveHotCabinet(uint32_t roll, int favourite) {
    int rows[kArcadeMaxCabinets] = {0};
    const int n = cabinetsOffered(rows);
    int tickets[kArcadeMaxCabinets + 1] = {0};   // the favourite holds a second
    int held = 0;
    for (int i = 0; i < n; ++i) {
        if (rows[i] == hotCabinet) continue;
        tickets[held++] = rows[i];
        if (rows[i] == favourite) tickets[held++] = rows[i];
    }
    if (held > 0) hotCabinet = tickets[roll % static_cast<uint32_t>(held)];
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
    for (const ItemDef* d : collectedItems)
        if (std::strcmp(d->id, id) == 0) return true;
    return false;
}

bool OperatorShelves::collect(const ItemDef& d) {
    if (itemCollected(d.id)) return false;
    collectedItems.push_back(&d);
    return true;
}

bool OperatorReveals::earned(const char* achievementId) const {
    const AchievementDef* d = achievementById(achievementId);
    return d && earned(*d);
}

WireSet<kAchievementWireCap> OperatorReveals::unannounced() const {
    // Off the catalogue: a number no row has any more has nothing to announce.
    WireSet<kAchievementWireCap> out;
    for (int i = 0; i < kAchievementCount; ++i) {
        const AchievementDef& d = kAchievements[i];
        if (earned(d) && !achNotified.has(d.wire)) out.add(d.wire);
    }
    return out;
}

int OperatorReveals::chaptersRead() const {
    int n = 0;
    for (int i = 0, total = storyEntryCount(); i < total; ++i)
        if (chapterRead(storyEntryAt(i).chapter)) ++n;
    return n;
}

bool OperatorReveals::creatureSeen(const char* id) const {
    for (const CreatureDef* c : seenCreatures)
        if (std::strcmp(c->id, id) == 0) return true;
    return false;
}

bool OperatorShelves::creatureRaised(const char* id) const {
    for (const CreatureDef* c : raisedCreatures)
        if (std::strcmp(c->id, id) == 0) return true;
    return false;
}

int OperatorShelves::deepestDive(const char* creatureId) const {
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

bool OperatorShelves::themeUnlocked(int row) const {
    const ThemeDef& t = kThemes[row];
    return t.source == ThemeSource::Start || (t.earnedById && itemCollected(t.earnedById));
}

uint32_t OperatorShelves::themesUnlocked() const {
    uint32_t m = 0;
    for (int i = 0; i < kThemeCount; ++i)
        if (themeUnlocked(i)) m |= 1u << i;
    return m;
}

bool Operator::quoteOffered(int quoteIndex, QuotePick pick) const {
    if (!reveals.opens(quotes()[quoteIndex].requiresAch)) return false;
    const bool solved = tallies.quoteTier(quoteIndex) == CryptogramTier::Solved;
    return solved == (pick == QuotePick::Solved);
}

bool Operator::quotesLeftToWin() const {
    for (int i = 0; i < quoteCount(); ++i)
        if (quoteOffered(i, QuotePick::Unsolved)) return true;
    return false;
}

std::vector<const EggLineDef*> Operator::eggLines(const ContentRegistry& reg) const {
    std::vector<const EggLineDef*> out;
    for (const EggLineDef* line : reg.allEggLines())
        if (reveals.opens(line->gatedBy)) out.push_back(line);
    return out;
}

}  // namespace mal
