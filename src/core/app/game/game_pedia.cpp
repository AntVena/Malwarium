// game_pedia.cpp: what the 'Pedia may reveal. The glimpsed-but-not-hatched creature set,
// the raised-species tally, this pet's palate, everything ever held, and which egg lines
// and hatchlings the operator's achievements have opened.
#include "core/content/content_homes.h"   // sceneForCreature: a raised creature brings its place
#include "core/app/game.h"

#include <cstdio>
#include <cstring>

namespace mal {

void Game::markCreatureRaised(const char* id) {
    if (player_.op.shelves.creatureRaised(id)) return;
    if (const CreatureDef* def = registry_.creature(id)) {
        // Its home becomes a background too. That is derived from this very list, so whether it is
        // new has to be asked before the push.
        const SceneId home = sceneForCreature(*def);
        const bool had = backgroundOwned(home);
        player_.op.shelves.raisedCreatures.push_back(def);
        if (!had) announceBackground(home);
        markSaveDirty();
    }
}

void Game::markCreatureSeen(const char* id) {
    // "raised" always wins over "seen"
    if (player_.op.shelves.creatureRaised(id) || creatureSeen(id)) return;
    if (const CreatureDef* def = registry_.creature(id)) {
        player_.op.reveals.seenCreatures.push_back(def);
        cueEmote(Emote::Question);
        markSaveDirty();
    }
}

bool Game::creatureSeen(const char* id) const {
    for (const CreatureDef* c : player_.op.reveals.seenCreatures)
        if (std::strcmp(c->id, id) == 0) return true;
    return false;
}

bool Game::petAteFood(const char* id) const {
    for (const ItemDef* d : player_.pet.foodsEaten)
        if (std::strcmp(d->id, id) == 0) return true;
    return false;
}

void Game::markFoodEaten(const ItemDef& d) {
    ensureFavouriteFood();
    if (!player_.pet.upgrades.favouriteFound && player_.pet.upgrades.favouriteFood == &d) {
        player_.pet.upgrades.favouriteFound = true;
        char buf[28];
        std::snprintf(buf, sizeof(buf), "FAVOURITE: %s", d.displayName);
        log_.push(LogEventType::ItemUsed, buf);
        unlockAchievement(ach::kFavouriteFood);
    }
    if (!petAteFood(d.id)) player_.pet.foodsEaten.push_back(&d);
}

void Game::ensureFavouriteFood() {
    if (player_.pet.upgrades.favouriteFood || player_.pet.upgrades.favouriteFound) return;
    std::vector<const ItemDef*> pool;
    for (const ItemDef* d : registry_.allItems())
        if (favouriteFoodEligible(*d)) pool.push_back(d);
    if (pool.empty()) return;
    player_.pet.upgrades.favouriteFood = pool[(lcgAdvance(rng_) >> 16) % pool.size()];
}

void Game::tasteFoods(int n) {
    for (const ItemDef* d : registry_.allItems()) {
        if (n <= 0) break;
        if (itemCategory(*d) != ItemDef::Category::Food) continue;
        if (petAteFood(d->id)) continue;
        markFoodEaten(*d);
        --n;
    }
}

void Game::sweepCollectedItems() {
    for (const auto& s : player_.bag.stacks())
        if (const ItemDef* d = registry_.item(s.id))
            if (player_.op.shelves.collect(*d)) markSaveDirty();
}

bool Game::hatchProcessUnlocked(const CreatureDef* proc) const {
    // This mirrors eggLineUnlocked one tier down: there the achievement earns a whole LINE, here a
    // rarer species within one.
    return !proc->gatedBy || hasAchievement(proc->gatedBy);
}

bool Game::eggLineUnlocked(const EggLineDef* line) const {
    return !line->gatedBy || hasAchievement(line->gatedBy);
}

std::vector<const EggLineDef*> Game::availableEggLines() const {
    std::vector<const EggLineDef*> out;
    for (const EggLineDef* line : registry_.allEggLines())
        if (eggLineUnlocked(line)) out.push_back(line);
    return out;
}

}  // namespace mal
