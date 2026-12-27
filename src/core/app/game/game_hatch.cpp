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
    // a fresh save LAYS THE EGG at idle. Line-select precursor: when more than one
    // egg line is unlocked, first present the choice (Ransomware vs Phishing);
    // layEgg() runs on the player's B. With a single line the modal skips itself and
    // boot goes straight to the egg.
    const auto lines = availableEggLines();   // only UNLOCKED lines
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
    // The egg IS the Boot-Sector creature, on-screen and
    // interactable, incubating over kBootHatchMs. It counts as a new pet immediately
    // (the egg is laid now; generation = its ordinal).
    // A new egg is a whole new Pet, so nothing of the last pet carries over: its level,
    // moves, mods, upgrades, palate, grants, USB patch and anything armed. This is the
    // single new-egg chokepoint (fresh boot, Store, CSF, resetToHatch). The egg owns its
    // line's moves. Installed mods are per-pet hardware, so an egg starts with none,
    // except the device's first egg, which keeps the sample mods Game() and resetToHatch
    // install. The spare pool is the player's and is untouched.
    player_.pet = Pet::laid(line, MoveLoadout::startingForLine(registry_, line->id),
                            player_.op.petsRaised > 0 ? ModSlots{} : player_.pet.mods, nowMs_);
    installPet(registry_.creature(line->eggCreatureId));
    player_.pet.settleSlots(registry_);
    // lifetime egg count; this pet's generation = its ordinal
    ++player_.op.petsRaised;
    player_.pet.generation = player_.op.petsRaised;
    // The generation ladder is swept off player_.op.petsRaised (AchSeries::PetsRaised), so
    // incrementing it here is the trigger, and it fires when the new egg is laid without
    // waiting for the hatch.
    show(Nav::Idle);
    persistSave();                       // a laid egg survives an immediate reboot
    startHatchGame(line);                // some lines play for the hatch bonus right now
}

void Game::startHatchGame(const EggLineDef* line) {
    // The applier for EggLineDef::hatchGame, where a line's hatch shape becomes
    // behaviour. Called with the egg already laid and parked at idle, so a kind that
    // does nothing here simply leaves the player there.
    switch (line->hatchGame) {
        case HatchGame::Decrypt:
            // The hatch board plays by the standard rules: no duplicate colours in the
            // key, and the feedback stays anonymous. Both are the arcade's dials, and
            // neither moves here.
            startDecryption(ArcadeDifficulty::Medium);
            break;
        case HatchGame::Clutch:
            startEggPick(kEggPickRounds);
            break;
        case HatchGame::Isolation:
            // The goal is the whole incubation clock, priced in bytes, so a clean
            // run is one that hatched the egg by itself, which WORM_WHISPERER tests.
            // Rounded up, so a clock that isn't a whole number of minutes still has
            // to be finished rather than merely reached.
            startIsolation(static_cast<int>(
                (player_.pet.bootHatchRemainMs + kIsolationDotMs - 1) / kIsolationDotMs));
            break;
        case HatchGame::Chroma:
            // The board as shipped: the window shrinks round by round and the water
            // never changes under the pet mid-window. Switching is only on the
            // arcade's HARD setting, because a hatch is a player's first minute with
            // a new line.
            startChroma(kChromaRounds, kChromaWindowMs, ChromaWater::Steady);
            break;
    }
    // The first egg of each line lays straight onto a board the player has never
    // seen, so that once the board opens paused under its own RULES page, led by
    // what the egg stakes (game_onboard.cpp). Every later egg of the line skips it.
    const Tip tip = line->hatchGame == HatchGame::Clutch    ? Tip::HatchClutch
                  : line->hatchGame == HatchGame::Isolation ? Tip::HatchIsolation
                  : line->hatchGame == HatchGame::Chroma    ? Tip::HatchChroma
                                                            : Tip::HatchDecrypt;
    if (!tipSeen(tip)) {
        markTipSeen(tip);
        openGameBrief();
        gameBrief_.markIntro();
    }
}

// Every hatch board banks what it won the moment its verdict is up, so B only leaves: power
// lost on the verdict keeps what the screen says was won.
void Game::leaveHatchBoard() {
    if (player_.pet.bootHatchRemainMs == 0) completeHatch();   // here, not a tick later
    else show(Nav::Idle);
}

void Game::accelerateEggHatch(uint32_t ms) {
    uint32_t& left = player_.pet.bootHatchRemainMs;
    left = left > ms ? left - ms : 0;
    // Reaching 0 by acceleration auto-hatches on the next tick (see update()); we
    // don't force the modal here so a walk/network step never yanks the screen away.
}

// An equal-weight draw over the Process creatures of the egg's line that are open to this
// player, so one egg can hatch different species. nullptr when none is.
const CreatureDef* Game::rollHatchProcess() {
    std::vector<const CreatureDef*> pool;
    for (const CreatureDef* c : registry_.allCreatures())
        if (c->stage == Stage::Process && c->line && player_.pet.line &&
            std::strcmp(c->line, player_.pet.line->id) == 0 && hatchProcessUnlocked(c))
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
    // The device's first pet hatches into the Caution band (kStartFragmentation), so
    // MAINT's "!" invites a defrag from its first minute, and a QUICK one can fail into
    // a care ERROR before the player knows what one is. One Defrag Tool makes that first
    // defrag a sure thing; MAINT lists it as the GUARANTEED row, one press of A away.
    if (player_.op.petsRaised == 1) {
        player_.bag.add(kDefragToolId, 1);
        log_.push(LogEventType::ItemGained, "GOT A DEFRAG TOOL");
    }
    player_.pet.stageEnteredMs = nowMs_;     // Process in-stage clock starts at hatch
    away_.hatched = player_.pet.creature;
    show(Nav::Idle);
    playSound(Sound::Hatch);
    persistSave();                // a freshly hatched pet survives an immediate reboot
}

const SpriteData* Game::hatchEggSprite() const {
    if (!player_.pet.line) return nullptr;
    const CreatureDef* egg = registry_.creature(player_.pet.line->eggCreatureId);
    return egg ? registry_.creatureSprite(*egg) : nullptr;
}

}  // namespace mal
