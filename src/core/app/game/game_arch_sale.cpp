// game_arch_sale.cpp (ARCH's SELL counter): what a finished Daemon on the rack trades for.
//
//   BITS:     priced on its level (daemonSaleBits).
//   REIMAGE:  the active pet, of the same species, goes back to its Script with a clean error log,
//             keeping the rest of what it earned. What a duplicate is for.
//   HOTFIX:   the active pet's care errors are cleared, whatever it is.
//
// Each leaves a RETIRED record. Release (game_arch.cpp) is the only way off the rack that does not.
#include "core/app/game.h"
#include "core/is_index.h"

#include <cstdio>
#include <cstring>

#include "tunables.h"

namespace mal {

namespace {

bool sameId(const char* a, const char* b) { return a && b && std::strcmp(a, b) == 0; }

// Does `script`'s evolution ever reach `daemonId`, by any route a Script->Daemon hop can take?
bool scriptReaches(const CreatureDef& script, const char* daemonId) {
    return sameId(script.evolvesToId, daemonId) || sameId(script.evolvesToGoodId, daemonId) ||
           sameId(script.evolvesToBadId, daemonId) ||
           sameId(script.evolvesToTrojanId, daemonId) ||
           sameId(script.evolvesToTrojanBadId, daemonId);
}

}  // namespace

const CreatureDef* Game::reimageScript(const CreatureDef* daemon) const {
    if (!daemon || daemon->stage != Stage::Daemon) return nullptr;
    // A Daemon one family reached by a Trojan divert has a Script on another family
    // (Rootgrub's Coaxeel). Its own family's Script is preferred where both exist, and
    // the divert's otherwise: reimaging a diverted pet hands it back the line it was
    // diverted off, which re-rolls the divert along with the branch.
    const CreatureDef* other = nullptr;
    for (const CreatureDef* c : registry_.allCreatures()) {
        if (c->stage != Stage::Script || !scriptReaches(*c, daemon->id)) continue;
        if (sameId(c->line, daemon->line)) return c;
        if (!other) other = c;
    }
    return other;
}

const char* Game::archSaleBlocker(SaleOffer offer, const SaveStoredPet& sold) const {
    switch (offer) {
        case SaleOffer::Bits:
            return nullptr;
        case SaleOffer::Reimage:
            if (!player_.pet.hatched() || !sameId(player_.pet.creature->id,
                                                  sold.id)) return "NEED TWIN ACTIVE";
            if (!reimageScript(player_.pet.creature)) return "NO SCRIPT FORM";
            return nullptr;
        case SaleOffer::Hotfix:
            if (!player_.pet.hatched()) return "NO ACTIVE PET";
            if (player_.pet.model.careMistakes() <= 0) return "ACTIVE HAS NONE";
            return nullptr;
    }
    return "";
}

bool Game::daemonOnRack() const {
    for (const SaveStoredPet& p : player_.op.arch.rack) {
        const CreatureDef* c = registry_.creature(p.id);
        if (c && c->stage == Stage::Daemon) return true;
    }
    return false;
}

void Game::reimageActivePet() {
    const CreatureDef* script = reimageScript(player_.pet.creature);
    if (!script) return;
    const char* oldLine = player_.pet.creature->line;
    installPet(script);
    // Back across a line (a diverted Daemon going home) is a new kit, the same re-seed
    // completeEvolution does going the other way. Within a line the pet keeps what it
    // learned, and gives up only what a Script cannot hold: the Daemon's slot, and any
    // move locked above the Script stage. The Daemon slot is unstamped too, because the
    // Daemon the retry reaches is the one that gets to type it.
    if (!sameId(oldLine, script->line)) {
        player_.pet.learnLine(registry_);
    } else {
        const int unlocked = MoveLoadout::slotsForStage(script->stage);
        for (int i = 0; i < kMaxMoveSlots; ++i) {
            if (i >= unlocked) {
                player_.pet.moves.unequip(i);
                player_.pet.slotKinds[i] = SlotKind::Unset;
                continue;
            }
            const char* id = player_.pet.moves.equipped(i);
            const MoveDef* m = id ? registry_.move(id) : nullptr;
            if (m && !moveUnlockedAtStage(*m, script->stage)) player_.pet.moves.unequip(i);
        }
        player_.pet.settleSlots(registry_);
    }
    // The clean error log is what makes the retry a retry: errors are what pick the
    // branch, and nothing else takes more than one of them away.
    player_.pet.model.setCareMistakes(0);
    // Whatever was steering the boundary the pet already crossed is spent with it.
    player_.pet.ejectUsb();
    player_.pet.stageEnteredMs = nowMs_;
}

void Game::archSellStored(int storedIdx, SaleOffer offer) {
    if (!isIndex(storedIdx, static_cast<int>(player_.op.arch.rack.size()))) return;
    const SaveStoredPet sold = player_.op.arch.rack[storedIdx];
    const CreatureDef* d = registry_.creature(sold.id);
    if (!d || d->stage != Stage::Daemon || archSaleBlocker(offer, sold)) return;

    switch (offer) {
        case SaleOffer::Bits:    player_.op.bits += daemonSaleBits(sold.combatLevel); break;
        case SaleOffer::Reimage: reimageActivePet(); break;
        case SaleOffer::Hotfix:  player_.pet.model.setCareMistakes(0); break;
    }

    player_.op.arch.rack.erase(player_.op.arch.rack.begin() + storedIdx);
    SaveRecord rec;
    std::strncpy(rec.id, sold.id, kSaveIdCap - 1);
    rec.status = static_cast<uint8_t>(RecordStatus::Retired);
    rec.generation = sold.generation;
    player_.op.arch.records.push_back(rec);

    // A reimage changes the pet on screen, so the habitat is where to see it; the other
    // two leave the player at the (now shorter) counter for the next sale.
    show(offer == SaleOffer::Reimage ? Nav::Idle : Nav::Submenu);
    persistSave();
}

}  // namespace mal
