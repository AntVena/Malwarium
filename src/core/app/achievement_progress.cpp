#include "core/app/achievement_progress.h"

#include <algorithm>
#include <cstring>

#include "core/content/content_recipes.h"            // kMergeRecipeCount
#include "core/content/creatures/creature_lines.h"   // kCreatureLines
#include "core/model/wild_roster.h"

namespace mal {

namespace {

template <typename Range, typename Pred>
int countWhere(const Range& range, Pred&& counts) {
    return static_cast<int>(std::count_if(std::begin(range), std::end(range), counts));
}
template <typename Pred>
int countBelow(int n, Pred&& counts) {
    int hits = 0;
    for (int i = 0; i < n; ++i) hits += counts(i) ? 1 : 0;
    return hits;
}

bool onLine(const CreatureDef* c, const char* line) {
    return c && c->line && line && std::strcmp(c->line, line) == 0;
}

int deepestDiveOnLine(const OperatorShelves& shelves, const char* line) {
    int best = 0;
    for (const SpeciesDive& s : shelves.speciesDives)
        if (onLine(s.def, line)) best = std::max(best, s.depth);
    return best;
}

// Capped rows only, and clamped to each row's cap: an uncapped or over-bought row cannot
// make up for a row never touched.
int cappedRigLevels(const RigAccount& rig) {
    int n = 0;
    for (int i = 0; i < kRigUpgradeCount; ++i)
        if (kRigUpgrades[i].maxLevel != kRigLevelUnlimited)
            n += std::min<int>(rig.level[i], kRigUpgrades[i].maxLevel);
    return n;
}

int cabinetTotal(const int (&tally)[kArcadeMaxCabinets]) {
    int n = 0;
    for (int i = 0; i < arcadeGameCount() && i < kArcadeMaxCabinets; ++i) n += tally[i];
    return n;
}
int cabinetTally(const int (&tally)[kArcadeMaxCabinets], const char* id) {
    const int row = arcadeGameIndexById(id);
    return row >= 0 && row < kArcadeMaxCabinets ? tally[row] : 0;
}

// The COLLECTION reads of the ARCH shelf. Each walks the rack rather than a tally, because
// it is an "at once" fact, and a released pet takes its contribution with it. The walks are
// O(n^2) in a rack that tops out at 64 entries and is only read on the achievement sweep.
using Rack = std::vector<SaveStoredPet>;

int copiesHeld(const Rack& rack, const SaveStoredPet& of) {
    return countWhere(rack, [&](const SaveStoredPet& p) { return std::strcmp(p.id, of.id) == 0; });
}

// Counting a slot only when nothing before it is the same species counts DISTINCT
// creatures: five Pingcubs are one.
bool firstOfItsSpecies(const Rack& rack, int slot) {
    for (int i = 0; i < slot; ++i)
        if (std::strcmp(rack[slot].id, rack[i].id) == 0) return false;
    return true;
}

int speciesHeld(const Rack& rack) {
    return countBelow(static_cast<int>(rack.size()),
                      [&](int i) { return firstOfItsSpecies(rack, i); });
}

int speciesHeldOnLine(const Rack& rack, const char* line, const ContentRegistry& reg) {
    return countBelow(static_cast<int>(rack.size()), [&](int i) {
        return onLine(reg.creature(rack[i].id), line) && firstOfItsSpecies(rack, i);
    });
}

// Counted over the SHIPPED line list, not over the ids on the shelf, so it measures the set
// achievementSeriesTotal does (kCreatureLineCount).
int linesHeld(const Rack& rack, const ContentRegistry& reg) {
    return countBelow(kCreatureLineCount, [&](int i) {
        return speciesHeldOnLine(rack, kCreatureLines[i].id, reg) > 0;
    });
}

int mostTwinsHeld(const Rack& rack) {
    int best = 0;
    for (const SaveStoredPet& p : rack) best = std::max(best, copiesHeld(rack, p));
    return best;
}

}  // namespace

int achievementProgress(const AchievementDef& d, const AchievementFacts& f) {
    const Operator& op = f.op;
    const OperatorTallies& tallies = op.tallies;
    const OperatorShelves& shelves = op.shelves;
    const Rack& rack = op.arch.rack;
    switch (d.series) {
        case AchSeries::Event: return 0;   // never swept: fired at its own event

        // The endless dive.
        case AchSeries::DeepWebDepth:     return shelves.deepestDiveEver();
        case AchSeries::DeepWebDepthLine: return deepestDiveOnLine(shelves, d.key);
        case AchSeries::SpeciesAtDepth:
            return countWhere(shelves.speciesDives,
                              [&](const SpeciesDive& s) { return s.depth >= d.param; });

        // The EXPL ladder and what lives on it.
        case AchSeries::BossWins:        return tallies.bossWins;
        case AchSeries::AreasCleared:    return op.world.areasCleared();
        case AchSeries::SubAreasCleared: return op.world.subAreasCleared();
        case AchSeries::TitlesUnlocked:  return op.world.titlesHeld();
        case AchSeries::StepsWalked:     return static_cast<int>(op.lifetimeSteps);
        case AchSeries::MalbeastsDefeated:
            return countBelow(kWildMalbeastCount,
                              [&](int i) { return op.reveals.malbeastsDefeated.has(i); });
        case AchSeries::SpeciesSeen:
            return static_cast<int>(op.reveals.seenCreatures.size());

        // What was ever raised. A line is read off this and not off the shelf: it is walked
        // one stage at a time, so nobody ever holds all of it at once.
        case AchSeries::PetsRaised: return op.petsRaised;
        case AchSeries::SpeciesRaised:
            return static_cast<int>(shelves.raisedCreatures.size());
        case AchSeries::LineRaised:
            return countWhere(shelves.raisedCreatures,
                              [&](const CreatureDef* c) { return onLine(c, d.key); });

        // The active pet's own two collections, counted off the very state the pages draw,
        // so a row can never claim a dish or a move the FOODS/MOVES grid does not light.
        // The innate move is owned without being in the pool (MoveLoadout::isInnate).
        case AchSeries::PetFoodsEaten: return static_cast<int>(f.pet.foodsEaten.size());
        case AchSeries::PetMovesKnown:
            return static_cast<int>(f.pet.moves.owned().size()) +
                   (f.pet.moves.defaultMove() ? 1 : 0);

        // Everything ever held.
        case AchSeries::FoodsCollected:
            return countWhere(shelves.collectedItems, [](const ItemDef* it) {
                return it->type == ItemDef::Type::Food;
            });
        case AchSeries::RarityCollected:
            return countWhere(shelves.collectedItems, [&](const ItemDef* it) {
                return static_cast<int>(it->rarity) == d.param;
            });
        case AchSeries::ItemCollected: return shelves.itemCollected(d.key) ? 1 : 0;
        case AchSeries::BitsHeld:      return op.bits;
        case AchSeries::RecipesKnown:
            return countBelow(kMergeRecipeCount, [&](int i) { return op.rig.recipeOwned(i); });
        case AchSeries::MergesCooked: return tallies.mergesCooked;
        case AchSeries::RigRowsOwned:
            return countBelow(kRigUpgradeCount, [&](int i) { return op.rig.owned(i); });
        case AchSeries::RigCappedLevels: return cappedRigLevels(op.rig);

        // Played.
        case AchSeries::StackerWins: return tallies.stackerWins;
        case AchSeries::ArcadePlays: return cabinetTotal(tallies.arcadePlays);
        case AchSeries::ArcadeWins:  return cabinetTotal(tallies.arcadeWins);
        case AchSeries::ArcadeLosses:
            return cabinetTotal(tallies.arcadePlays) - cabinetTotal(tallies.arcadeWins);
        case AchSeries::ArcadeCabinetWins: return cabinetTally(tallies.arcadeWins, d.key);
        case AchSeries::ArcadeCabinetBest: return cabinetTally(tallies.arcadeBest, d.key);
        case AchSeries::TourneyWins:       return tallies.tourneyWins;
        case AchSeries::QuotesSolved:      return tallies.quotesSolved();

        // Over the air.
        case AchSeries::NetworksSeen:  return op.networksSeen;
        case AchSeries::Handshakes:    return op.cant.handshakesSeen;
        case AchSeries::PeersMet:      return f.peersMet;
        case AchSeries::PvpWins:       return tallies.pvpWins;
        case AchSeries::FlagsTaken:    return tallies.flagsTaken;
        case AchSeries::FlagsDefended: return tallies.flagsDefended;
        case AchSeries::FlagsHeld:     return tallies.flagsHeld;

        // On the shelf right now.
        case AchSeries::RackHeld:     return static_cast<int>(rack.size());
        case AchSeries::RackSpecies:  return speciesHeld(rack);
        case AchSeries::RackLines:    return linesHeld(rack, f.reg);
        case AchSeries::RackLineHeld: return speciesHeldOnLine(rack, d.key, f.reg);
        case AchSeries::RackTwins:    return mostTwinsHeld(rack);
    }
    return 0;
}

}  // namespace mal
