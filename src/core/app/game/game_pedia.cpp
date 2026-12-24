// game_pedia.cpp: what the 'Pedia may reveal. The glimpsed-but-not-hatched creature set,
// the raised-species tally, this pet's palate, everything ever held, and which egg lines
// and hatchlings the operator's achievements have opened.
#include "core/content/content_homes.h"   // sceneForCreature: a raised creature brings its place
#include "core/app/game.h"

#include <cstdio>
#include <cstring>

namespace mal {

void Game::markCreatureRaised(const char* id) {
    if (!id || player_.op.shelves.creatureRaised(id)) return;   // already tallied: idempotent
    if (const CreatureDef* def = registry_.creature(id)) {
        // Raising a creature is also how its HOME becomes a background the operator may
        // choose (content/content_backgrounds.h). Ownership is derived from this very
        // list, so whether it is new has to be asked before the push.
        const SceneId home = sceneForCreature(*def);
        const bool had = backgroundOwned(home);
        player_.op.shelves.raisedCreatures.push_back(def);
        if (!had) announceBackground(home);
        markSaveDirty();
    }
}

void Game::markCreatureSeen(const char* id) {
    // "raised" always wins over "seen"
    if (!id || player_.op.shelves.creatureRaised(id)) return;
    for (const CreatureDef* c : player_.op.reveals.seenCreatures)
        if (std::strcmp(c->id, id) == 0) return;    // already glimpsed: idempotent
    if (const CreatureDef* def = registry_.creature(id)) {
        player_.op.reveals.seenCreatures.push_back(def);
        cueEmote(Emote::Question);
        markSaveDirty();
    }
}

bool Game::creatureSeen(const char* id) const {
    if (!id) return false;
    for (const CreatureDef* c : player_.op.reveals.seenCreatures)
        if (std::strcmp(c->id, id) == 0) return true;
    return false;
}

bool Game::petAteFood(const char* id) const {
    if (!id) return false;
    for (const ItemDef* d : player_.pet.foodsEaten)
        if (std::strcmp(d->id, id) == 0) return true;
    return false;
}

void Game::markFoodEaten(const ItemDef& d) {
    // Foods only. The palate is what the pet has EATEN, and the grid it feeds shows the
    // kitchen: a Backup Drive is used without being eaten, so it would leave a gap
    // cooking can never fill.
    if (itemCategory(d) != ItemDef::Category::Food) return;
    ensureFavouriteFood();
    if (!player_.pet.upgrades.favouriteFound && player_.pet.upgrades.favouriteFood == &d) {
        player_.pet.upgrades.favouriteFound = true;
        char buf[28];
        std::snprintf(buf, sizeof(buf), "FAVOURITE: %s", d.displayName);
        log_.push(LogEventType::ItemUsed, buf);
        unlockAchievement(ach::kFavouriteFood);
        markSaveDirty();
    }
    if (petAteFood(d.id)) return;
    player_.pet.foodsEaten.push_back(&d);
    markSaveDirty();
}

void Game::ensureFavouriteFood() {
    if (player_.pet.upgrades.favouriteFood || player_.pet.upgrades.favouriteFound) return;
    // An Epic dish this pet has already taken the once-per-life grant of can never be
    // fed to it again, so it would be a favourite nobody could find.
    const PetLifetimeGates gates = petLifetimeGates();
    std::vector<const ItemDef*> pool;
    for (const ItemDef* d : registry_.allItems())
        if (d && favouriteFoodEligible(*d) && !lifetimeGrantSpent(*d, gates))
            pool.push_back(d);
    if (pool.empty()) return;
    // FNV-1a over the species, folded with the generation, the clock and the shared
    // sequence's current value, then a murmur finaliser so neighbouring inputs land far
    // apart. Two pets of one species still get their own roll.
    uint32_t h = 2166136261u;
    for (const char* c = player_.pet.creature ? player_.pet.creature->id : ""; *c; ++c)
        h = (h ^ static_cast<uint8_t>(*c)) * 16777619u;
    h ^= static_cast<uint32_t>(player_.pet.generation) * 0x9e3779b9u;
    h ^= nowMs_ ^ rng_;
    h ^= h >> 16; h *= 0x85ebca6bu; h ^= h >> 13; h *= 0xc2b2ae35u; h ^= h >> 16;
    player_.pet.upgrades.favouriteFood = pool[h % pool.size()];
    markSaveDirty();
}

void Game::tasteFoods(int n) {
    for (const ItemDef* d : registry_.allItems()) {
        if (n <= 0) break;
        if (!d || itemCategory(*d) != ItemDef::Category::Food) continue;
        if (petAteFood(d->id)) continue;
        markFoodEaten(*d);
        --n;
    }
}

void Game::sweepCollectedItems() {
    for (const auto& s : player_.bag.stacks()) {
        if (s.qty <= 0 || player_.op.shelves.itemCollected(s.id)) continue;
        if (const ItemDef* d = registry_.item(s.id)) {
            player_.op.shelves.collectedItems.push_back(d);
            markSaveDirty();
        }
    }
}

// --- Achievements ----------------------------------------------------------------

bool Game::hatchProcessUnlocked(const CreatureDef* proc) const {
    if (!proc) return false;
    // A Process row states its own gate (CreatureDef::gatedBy); an ungated row is always
    // in its line's random hatch pool (rollHatchProcess). Phishlet is the one gated row
    // today (the deep-dive reward catch on the Phishing line), so a fresh Phishing egg
    // hatches Tadpoll until the player has dived deep, then Tadpoll-or-Phishlet at 50/50
    // (two equal-weight Process members). This mirrors eggLineUnlocked one tier down:
    // there the achievement earns a whole LINE, here the rarer species within one.
    return !proc->gatedBy || hasAchievement(proc->gatedBy);
}

bool Game::eggLineUnlocked(const EggLineDef* line) const {
    if (!line) return false;
    // A line states its own gate (EggLineDef::gatedBy); an ungated row is always on
    // line-select. Three of the four are earned today, and each asks for the kind of
    // play it is about: Phishing for the endless zone (the first DeepWeb-depth
    // milestone), Worm for REPLICATING (the archive holding two of one species at once,
    // fired from archStoreActive), Metamorphic for the MIRROR. The pet meeting its own
    // species over the LINK or in the arena. Ransomware, the default, is given.
    return !line->gatedBy || hasAchievement(line->gatedBy);
}

std::vector<const EggLineDef*> Game::availableEggLines() const {
    std::vector<const EggLineDef*> out;
    for (const EggLineDef* line : registry_.allEggLines())
        if (eggLineUnlocked(line)) out.push_back(line);
    return out;
}

}  // namespace mal
