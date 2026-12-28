// game_hatch.cpp: a pet's beginning. Choosing a line, laying its egg, the board that egg is
// cracked on, and what comes out.
#include "core/app/game.h"

#include <cstring>

#include "tunables.h"
#include "core/content/content_tables.h"   // kDefragToolId
#include "core/model/lcg.h"

namespace mal {

void Game::endEveryRun() {
    walk_.end();
    maint_.reset();
    feeding_.reset();
    arcade_.reset();
    cryptogramRun_.reset();
    eggPick_.reset();
    wifi_.reset();
    fight_ = Fight{};
    gauntlet_.reset();
    tourney_.reset();
}

void Game::startHatch() {
    endEveryRun();
    // With one line there is nothing to choose, so its egg is laid at once.
    const auto lines = player_.op.eggLines(registry_);
    if (lines.size() > 1) {
        installPet(nullptr);         // empty save while choosing (no egg laid yet)
        player_.pet.line = nullptr;
        lineSelect_.open();
        show(Nav::ModalLineSelect);
        // Power lost on this screen comes back to it, with the operator as they stand.
        persistSave();
        return;
    }
    layEgg(lines.front());
}

void Game::layEgg(const EggLineDef* line) {
    // The one way to a new egg, and a whole new Pet: nothing of the last one carries over. The
    // spare pool is the player's. The device's first egg keeps the sample mods it was given.
    player_.pet = Pet::laid(line, MoveLoadout::startingForLine(registry_, line->id),
                            player_.op.petsRaised > 0 ? ModSlots{} : player_.pet.mods);
    installPet(registry_.creature(line->eggCreatureId));
    player_.pet.settleSlots(registry_);
    player_.pet.generation = ++player_.op.petsRaised;
    show(Nav::Idle);
    persistSave();
    startHatchGame(line);
}

namespace {
Tip rulesTip(HatchGame board) {
    switch (board) {
        case HatchGame::Decrypt:   return Tip::HatchDecrypt;
        case HatchGame::Clutch:    return Tip::HatchClutch;
        case HatchGame::Isolation: return Tip::HatchIsolation;
        case HatchGame::Chroma:    return Tip::HatchChroma;
    }
    return Tip::HatchDecrypt;
}
}  // namespace

void Game::startHatchGame(const EggLineDef* line) {
    // Each at its standard rules: this is a player's first minute with a new line.
    switch (line->hatchGame) {
        case HatchGame::Decrypt: startDecryption(ArcadeDifficulty::Medium); break;
        case HatchGame::Clutch:  startEggPick(kEggPickRounds); break;
        case HatchGame::Isolation:
            // The goal is the whole incubation clock in bytes, rounded up: a clean run hatches
            // the egg by itself (WORM_WHISPERER).
            startIsolation(static_cast<int>(
                (player_.pet.bootHatchRemainMs + kIsolationDotMs - 1) / kIsolationDotMs));
            break;
        case HatchGame::Chroma:
            startChroma(kChromaRounds, kChromaWindowMs, ChromaWater::Steady);
            break;
    }
    // The first egg of a line opens its board paused under its own RULES (game_onboard.cpp).
    const Tip tip = rulesTip(line->hatchGame);
    if (tipSeen(tip)) return;
    markTipSeen(tip);
    openGameBrief();
    gameBrief_.markIntro();
}

// Every hatch board banks what it won the moment its verdict is up, so B only leaves: power
// lost on the verdict keeps what the screen says was won.
void Game::leaveHatchBoard() {
    if (player_.pet.bootHatchRemainMs == 0) completeHatch();   // here, not a tick later
    else show(Nav::Idle);
}

void Game::accelerateEggHatch(uint32_t ms) {
    // At 0 the next tick hatches it, so a step or a network never pulls the screen away here.
    uint32_t& left = player_.pet.bootHatchRemainMs;
    left = left > ms ? left - ms : 0;
}

// An equal-weight draw over the Process creatures of the egg's line that are open to this
// player, so one egg can hatch different species. nullptr when none is.
const CreatureDef* Game::rollHatchProcess() {
    std::vector<const CreatureDef*> pool;
    for (const CreatureDef* c : registry_.allCreatures())
        if (c->stage == Stage::Process && c->line && player_.pet.line &&
            std::strcmp(c->line, player_.pet.line->id) == 0 && player_.op.reveals.opens(c->gatedBy))
            pool.push_back(c);
    if (pool.empty()) return nullptr;
    return pool[(lcgAdvance(rng_) >> 16) % pool.size()];
}

void Game::completeHatch() {
    const CreatureDef* next = rollHatchProcess();
    if (!next) return;            // nothing to hatch into: it stays an egg
    installPet(next);
    player_.pet.model = PetModel();          // a Process starts on full vitals
    player_.pet.settleSlots(registry_);
    player_.pet.bootHatchRemainMs = 0;       // cracked open early, some of the clock is left
    // MAINT asks the device's first pet for a defrag at once (kStartFragmentation), and a quick
    // one can fail into a care ERROR. The tool makes that first one certain.
    if (player_.op.petsRaised == 1) {
        player_.bag.add(kDefragToolId, 1);
        log_.push(LogEventType::ItemGained, "GOT A DEFRAG TOOL");
    }
    player_.pet.stageEnteredMs = nowMs_;     // Process in-stage clock starts at hatch
    away_.hatched = player_.pet.creature;
    show(Nav::Idle);
    playSound(Sound::Hatch);
    persistSave();
}

const SpriteData* Game::hatchEggSprite() const {
    if (!player_.pet.line) return nullptr;
    const CreatureDef* egg = registry_.creature(player_.pet.line->eggCreatureId);
    return egg ? registry_.creatureSprite(*egg) : nullptr;
}

}  // namespace mal
