#include "core/app/game.h"

#include <cstdio>
#include <iterator>

#include "core/app/game_rig_shop.h"

// game_offer.cpp: gear for an endless run and the egg's accelerator, put in front of the player at
// the one press they matter, since left in the bag they are forgotten. What is offered passes the
// ITEMS screen's own itemGate, so nothing shown here would be refused there.

namespace mal {

static_assert(std::size(kAutoGearRows) == kEndlessZoneCount);

std::vector<const ItemDef*> Game::usableHeldItems() const {
    // Inventory order, so the rows are stable while a list is open and testable.
    std::vector<const ItemDef*> out;
    for (const auto& s : player_.bag.stacks()) {
        const ItemDef* d = registry_.item(s.id);
        if (d && !itemGate(*d, ItemUseFrom::Bag)) out.push_back(d);
    }
    return out;
}

std::vector<const ItemDef*> Game::eggOfferItems() const {
    std::vector<const ItemDef*> out;
    for (const ItemDef* d : usableHeldItems())
        if (d->use == ItemDef::Use::DecryptEgg) out.push_back(d);
    return out;
}

void Game::enterEndlessZone(int zone) {
    // The zone's auto-gear service at YES or NO answers the prep screen without showing it.
    // ASK, and a rig without the row, get the screen, which is how a player meets the loadout
    // at all.
    if (!player_.op.world.zoneOpen(zone)) return;
    const RigRow autoGear = kAutoGearRows[zone];
    if (player_.op.rig.serviceOwned(autoGear) &&
        player_.op.rig.serviceMode(autoGear) != ServiceMode::Ask) {
        startGeared(zone);
        return;
    }
    openGearPrep(zone);
}

void Game::startGeared(int zone) {
    // The zone's auto-gear service when owned: YES arms the best of each, NO arms nothing.
    // At ASK, or unowned, the standing loadout is the answer the prep screen last gave.
    const RigRow autoGear = kAutoGearRows[zone];
    if (player_.op.rig.serviceOwned(autoGear)) {
        switch (player_.op.rig.serviceMode(autoGear)) {
            case ServiceMode::On:
                armGearItem(gearChoices(zone, GearSlot::Start).best());
                armGearItem(gearChoices(zone, GearSlot::Device).best());
                startEndlessZone(zone);
                return;
            case ServiceMode::Off: startEndlessZone(zone); return;
            case ServiceMode::Ask: break;
        }
    }
    goWithLoadout(zone);
}

void Game::openGearPrep(int zone) {
    gearPrep_.open(zone, nav_);
    show(Nav::GearPrep);
}

void Game::goWithLoadout(int zone) {
    armGearItem(gearPickItem(zone, GearSlot::Start));
    armGearItem(gearPickItem(zone, GearSlot::Device));
    startEndlessZone(zone);
}

void Game::leaveGearPrep(Nav backTo) {
    // Nothing has started and nothing is spent; a pick changed here still stands.
    show(backTo);
}

void Game::cycleGearPick(int zone, GearSlot s) {
    GearPick& pick = player_.op.gear[zone].pick(s);
    pick = gearChoices(zone, s).after(pick);
    markSaveDirty();
}

void Game::toggleAutoRestart(int zone) {
    bool& on = player_.op.gear[zone].autoRestart;
    on = !on;
    markSaveDirty();
}

void Game::openItemOffer() {
    player_.pet.eggOfferMade = true;   // asked once per egg, answered or not
    if (eggOfferItems().empty()) return;
    itemOffer_.open();
    show(Nav::ItemOffer);
}

void Game::leaveItemOffer() {
    show(Nav::Idle);
}

}  // namespace mal
